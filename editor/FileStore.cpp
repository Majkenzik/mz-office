#include "FileStore.h"
#include "PlatformPaths.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QSaveFile>
#include <QTemporaryDir>
#include <archive.h>
#include <archive_entry.h>
#include <memory>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <stdio.h>

namespace {
using PlatformPaths::documents;
QString recovery() { return documents() + ".mz-recovery/"; }
QString versions() { return documents() + ".mz-backup/"; }
const QStringList formats{"odt", "docx", "ods", "xlsx", "pdf"};

QStringList list(const QString &dir)
{
    QStringList filters;
    for (const auto &format : formats)
        filters << "*." + format;
    return QDir(dir).entryList(filters, QDir::Files | QDir::NoSymLinks | QDir::Readable, QDir::Time);
}

bool privateFolder(const QString &path)
{
    const auto name = QFile::encodeName(QDir::cleanPath(path));
    struct stat s{};
    if (::mkdir(name, 0700) && errno != EEXIST)
        return false;
    return ::lstat(name, &s) == 0 && S_ISDIR(s.st_mode)
        && s.st_uid == ::getuid() && !(s.st_mode & 0077);
}

bool backup(const QString &current, const QString &name, const QByteArray &hash)
{
    auto dir = versions();
    if (!privateFolder(dir))
        return false;
#ifdef Q_OS_MACOS
    if (QFileInfo(current).absolutePath() != QDir(documents()).absolutePath()) {
        // Keep backups from different user-selected directories separate.
        dir += QCryptographicHash::hash(QFileInfo(current).absolutePath().toUtf8(),
                                         QCryptographicHash::Sha256).toHex() + "/";
        if (!privateFolder(dir)) return false;
    }
#endif
    if (QFileInfo(dir + name).isSymLink())
        return false;
    QFile src(current);
    QSaveFile dest(dir + name);
    if (!src.open(QIODevice::ReadOnly) || !dest.open(QIODevice::WriteOnly))
        return false;
    QCryptographicHash check(QCryptographicHash::Sha256);
    QByteArray chunk(128 * 1024, Qt::Uninitialized);
    while (!src.atEnd()) {
        auto n = src.read(chunk.data(), chunk.size());
        if (n <= 0 || dest.write(chunk.constData(), n) != n)
            return false;
        check.addData(QByteArrayView(chunk.constData(), n));
    }
    return check.result() == hash && dest.commit();
}

// On both systems, creation must fail atomically if another writer wins
// between the initial existence check and publication of the staged file.
int publishNew(const QByteArray &from, const QByteArray &to)
{
#ifdef Q_OS_MACOS
    return ::renameatx_np(AT_FDCWD, from.constData(), AT_FDCWD, to.constData(), RENAME_EXCL);
#else
    return ::renameat2(AT_FDCWD, from.constData(), AT_FDCWD, to.constData(), RENAME_NOREPLACE);
#endif
}

QString writeStaged(const QString &dir, const QString &name, const QByteArray &expected,
                    const FileStore::Export &write, bool draft)
{
    const QString target = dir + name;
    const auto fmt = QFileInfo(name).suffix().toLower();
    const QString failure = "Błąd zapisu. Sprawdź wolne miejsce i uprawnienia do katalogu.";
    const QString conflict = "Plik zmienił się na dysku. Zapisz kopię pod inną nazwą.";
    const QString taken = "Ta nazwa jest już zajęta. Wybierz inną.";
    if (!formats.contains(fmt) || name.startsWith('.') || name.contains('/') || name.contains(QChar::Null))
        return "Niepoprawna nazwa pliku.";
    QLockFile lock(dir + ".mz-" + QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha256).toHex() + ".lock");
    if (!lock.tryLock(0))
        return "Zapis jest zablokowany. Sprawdź uprawnienia lub inne okna MZ Office.";
    if (QFileInfo(target).isSymLink() || (!draft && expected.isEmpty() && QFileInfo::exists(target)))
        return taken;
    if (!expected.isEmpty() && FileStore::digest(target) != expected)
        return conflict;

    QTemporaryDir stage(dir + ".mz-XXXXXX");
    const auto temp = stage.filePath("export." + fmt);
    if (!stage.isValid() || !write(temp) || !FileStore::validPackage(temp, fmt, true))
        return failure;
    QFile output(temp);
    if (!output.open(QIODevice::ReadWrite) || !output.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || ::fsync(output.handle()) != 0)
        return failure;
    output.close();
    if (!expected.isEmpty()) {
        if (!backup(target, name, expected))
            return "Nie udało się zabezpieczyć poprzedniej wersji. Zapisz kopię.";
        if (QFileInfo(target).isSymLink() || FileStore::digest(target) != expected)
            return conflict;
    }
    const auto from = QFile::encodeName(temp), to = QFile::encodeName(target);
    if (draft || !expected.isEmpty()) {
        if (::rename(from, to) != 0)
            return failure;
    } else if (publishNew(from, to) != 0) {
        return errno == EEXIST ? taken : failure;
    }
    int fd = ::open(QFile::encodeName(dir), O_RDONLY | O_DIRECTORY);
    if (fd >= 0) {
        ::fsync(fd);
        ::close(fd);
    }
    return {};
}
}

QStringList FileStore::files() { return list(documents()); }
QStringList FileStore::drafts()
{
    return QFileInfo::exists(recovery()) && privateFolder(recovery()) ? list(recovery()) : QStringList{};
}

QString FileStore::source(const QString &name)
{
    if (name == ":import") {
        const auto path = PlatformPaths::incoming();
        if (path.isEmpty()) return {};
        const auto entries = list(path);
        return entries.size() == 1 ? path + entries.first() : QString();
    }
    if (name.startsWith(":draft/") && drafts().contains(name.mid(7)))
        return recovery() + name.mid(7);
    return files().contains(name) ? documents() + name : QString();
}

QString FileStore::outputName(QString base, const QString &format)
{
    base = base.trimmed();
    if (base.endsWith("." + format, Qt::CaseInsensitive))
        base.chop(format.size() + 1);
    if (base.trimmed().isEmpty() || base.startsWith('.') || base.contains('/')
        || base.toUtf8().size() > 230 || !formats.contains(format))
        return {};
    for (QChar c : base)
        if (!c.isPrint())
            return {};
    return base.trimmed() + "." + format;
}

QByteArray FileStore::digest(const QString &path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return {};
    return hash.result();
}

bool FileStore::validPackage(const QString &path, const QString &format, bool verifyOutput)
{
    if (format == "pdf") {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) && f.read(1024).contains("%PDF-")
            && f.seek(qMax<qint64>(0, f.size() - 2048)) && f.readAll().contains("%%EOF");
    }
    const QByteArray main = format == "docx" ? "word/document.xml"
        : format == "xlsx" ? "xl/workbook.xml" : "content.xml";
    std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), &archive_read_free);
    // A streaming ZIP reader may accept a truncated export with a missing
    // central directory. Only a complete package can replace the original.
    archive_read_support_format_zip_seekable(reader.get());
    if (archive_read_open_filename(reader.get(), QFile::encodeName(path), 65536) != ARCHIVE_OK)
        return false;
    archive_entry *entry = nullptr;
    bool found = false;
    int status;
    while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
        if (archive_entry_pathname(entry) && main == archive_entry_pathname(entry)) {
            if (found || archive_entry_size(entry) <= 0 || archive_entry_is_encrypted(entry))
                return false;
            found = true;
        }
        // Check the CRC of each exported member before publishing. Do not
        // expand all members of an arbitrary input file during preflight.
        if (verifyOutput) {
            char buffer[65536];
            la_ssize_t n;
            while ((n = archive_read_data(reader.get(), buffer, sizeof(buffer))) > 0) {}
            if (n < 0)
                return false;
        }
    }
    return found && status == ARCHIVE_EOF;
}

QString FileStore::publish(const QString &name, const QByteArray &expectedDigest, const Export &write,
                           const QString &directory)
{
#ifdef Q_OS_MACOS
    if (!directory.isEmpty() && QDir::isAbsolutePath(directory))
        return writeStaged(QDir::cleanPath(directory) + "/", name, expectedDigest, write, false);
#endif
    if (!directory.isEmpty()) return "Nieprawidłowy katalog docelowy.";
    return writeStaged(documents(), name, expectedDigest, write, false);
}

// Separate windows run in separate PID namespaces. The kernel lock on this
// sibling file survives atomic replacement of the actual recovery snapshot.
std::unique_ptr<QFile> FileStore::claimDraft(const QString &name)
{
    if (!privateFolder(recovery()) || name.contains('/') || name.isEmpty())
        return {};
    auto file = std::make_unique<QFile>(recovery() + "." + name + ".lease");
    const int fd = ::open(QFile::encodeName(file->fileName()), O_CREAT | O_NOFOLLOW | O_RDWR | O_CLOEXEC, 0600);
    if (fd < 0)
        return {};
    if (::flock(fd, LOCK_EX | LOCK_NB) || !file->open(fd, QIODevice::ReadWrite, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return {};
    }
    return file;
}

QString FileStore::checkpoint(const QString &name, const Export &write)
{
    return privateFolder(recovery()) ? writeStaged(recovery(), name, {}, write, true)
                                   : "Nie można utworzyć prywatnego katalogu odzyskiwania.";
}

void FileStore::removeDraft(const QString &name)
{
    if (name.isEmpty() || name.contains('/') || !privateFolder(recovery()))
        return;
    QFile::remove(recovery() + name);
    QFile::remove(recovery() + "." + name + ".lease");
}
