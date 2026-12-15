// Run only with storage.sh, inside a fresh, size-limited tmpfs.
#include "FileStore.h"
#include <QCoreApplication>
#include <QDir>
#include <QDebug>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
void require(bool ok, const char *what)
{
    if (!ok) {
        qCritical() << "FAIL" << what;
        std::exit(1);
    }
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    struct statfs fs{};
    require(!statfs("/documents", &fs) && fs.f_type == TMPFS_MAGIC
        && fs.f_blocks * fs.f_bsize <= 1024 * 1024 && QDir("/documents").isEmpty(),
        "Expected an empty, isolated 1 MiB tmpfs");

    const QString name = "Raport.docx";
    const auto target = "/documents/" + name;
    const auto digest = FileStore::digest("/original");
    auto unchanged = [&] { return FileStore::digest(target) == digest; };
    require(!digest.isEmpty() && QFile::copy("/original", target) && unchanged(), "fixture");

    int error = 0;
    auto failure = FileStore::publish(name, digest, [&](const QString &path) {
        const int fd = ::open(QFile::encodeName(path), O_CREAT | O_EXCL | O_WRONLY, 0600);
        if (fd < 0)
            return false;
        char data[8192] = {};
        for (int i = 0; i < 256; ++i) {
            if (::write(fd, data, sizeof(data)) < 0) {
                error = errno;
                break;
            }
        }
        ::close(fd);
        return false;
    });
    require(error == ENOSPC && !failure.isEmpty() && unchanged(), "ENOSPC");
    qInfo() << "PASS ENOSPC";

    require(!::chmod("/documents", 0500), "chmod");
    const int fd = ::open("/documents/.permission-check", O_CREAT | O_EXCL | O_RDWR, 0600);
    require(fd < 0 && errno == EACCES, "Expected EACCES");
    bool started = false;
    failure = FileStore::publish(name, digest, [&](const QString &) { started = true; return true; });
    require(!failure.isEmpty() && !started && unchanged() && !::chmod("/documents", 0700), "EACCES");
    qInfo() << "PASS EACCES";

    // Terminate only this test's own writer after its first two bytes.
    const auto pid = ::fork();
    require(pid >= 0, "fork");
    if (pid == 0) {
        FileStore::publish(name, digest, [](const QString &path) -> bool {
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly) || f.write("PK", 2) != 2 || !f.flush())
                _exit(2);
            std::raise(SIGKILL);
            _exit(3);
        });
        _exit(4);
    }
    int status = 0;
    require(::waitpid(pid, &status, 0) == pid && WIFSIGNALED(status)
        && WTERMSIG(status) == SIGKILL && unchanged(), "partial write");
    qInfo() << "PASS SIGKILL during partial write";

    failure = FileStore::publish(name, digest, [](const QString &path) {
        return QFile::copy("/updated", path);
    });
    require(failure.isEmpty() && !unchanged() && FileStore::digest(target) == FileStore::digest("/updated")
        && FileStore::digest("/documents/.mz-backup/" + name) == digest, "retry and backup");
    qInfo() << "PASS retry and backup";
}
