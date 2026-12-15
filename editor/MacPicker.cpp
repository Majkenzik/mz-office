#include "MacPicker.h"
#include "OfficePage.h"
#include "PlatformPaths.h"

#include <QApplication>
#include <QFileDialog>
#include <QFileOpenEvent>
#include <QMessageBox>
#include <QTimer>

namespace {
// Copy only the selected regular file into a fresh private staging directory.
// A failed or cancelled import must leave the active document untouched.
bool stage(const QString &path, bool image)
{
    const QFileInfo original(path);
    const auto suffix = original.suffix().toLower();
    const QStringList images{"png", "jpg", "jpeg"};
    const QStringList formats{"odt", "docx", "ods", "xlsx", "pdf"};
    const auto dir = PlatformPaths::incoming();
    if (dir.isEmpty() || !original.isAbsolute() || !original.isFile() || original.isSymLink()
        || !(image ? images : formats).contains(suffix))
        return false;
    auto name = image ? "image." + suffix : original.fileName();
    while (name.startsWith('.')) name.remove(0, 1);
    if (name.isEmpty() || QFileInfo(name).suffix().isEmpty()) return false;
    QTemporaryDir tmp(dir + ".incoming-XXXXXX");
    const auto copy = tmp.filePath(name);
    if (!tmp.isValid() || !QFile::copy(path, copy)
        || !QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner))
        return false;
    const auto files = QDir(dir).entryList(QDir::Files);
    for (const auto &old : files)
        if (!QFile::remove(dir + old)) return false;
    return QFile::rename(copy, dir + name);
}
}

MacPicker::MacPicker()
{
    qApp->installEventFilter(this);
}

void MacPicker::attach(QQuickWindow *window)
{
    m_window = window;
    QTimer::singleShot(0, this, &MacPicker::receivePending);
}

bool MacPicker::eventFilter(QObject *target, QEvent *event)
{
    if (target == qApp && event->type() == QEvent::FileOpen) {
        const auto url = static_cast<QFileOpenEvent *>(event)->url();
        if (!url.isLocalFile()) return false;
        m_pending.enqueue(url.toLocalFile());
        QTimer::singleShot(0, this, &MacPicker::receivePending);
        return true;
    }
    if (target == qApp && event->type() == QEvent::Quit && m_window && m_window->isVisible()) {
        // Use the same save/keep editing decision as the window close button.
        if (!m_window->property("free").toBool() || !m_window->close()) {
            event->ignore();
            return true;
        }
    }
    return false;
}

void MacPicker::receivePending()
{
    if (!m_window || !m_window->property("free").toBool() || m_pending.isEmpty()) return;
    // The editor has one active document. Don't replace a just-opened file
    // with another one from the same Finder selection.
    const auto path = m_pending.dequeue();
    const bool multiple = !m_pending.isEmpty();
    m_pending.clear();
    if (stage(path, false)) {
        m_window->showNormal();
        m_window->requestActivate();
        emit finderFile();
    } else {
        emit finished("E");
    }
    if (multiple)
        QMessageBox::information(nullptr, "MZ Office", "Możesz otworzyć jeden dokument naraz. Wybrano pierwszy plik.");
}

void MacPicker::choose(bool pdfOnly, bool image)
{
    const QString filter = image ? "Obrazy (*.png *.jpg *.jpeg)"
        : pdfOnly ? "PDF (*.pdf)" : "Dokumenty (*.odt *.docx *.ods *.xlsx *.pdf)";
    const auto path = QFileDialog::getOpenFileName(nullptr, image ? "Wstaw obraz" : "Otwórz kopię", {}, filter);
    if (path.isEmpty()) emit finished("N");
    else if (pdfOnly && !path.endsWith(".pdf", Qt::CaseInsensitive)) emit finished("E");
    else emit finished(stage(path, image) ? "Y" : "E");
}

bool MacPicker::saveAs(OfficePage *editor, bool pdfExport)
{
    if (!editor || !editor->ready() || editor->pdf()) return false;
    auto types = editor->sheet() ? QStringList{"ods", "xlsx"} : QStringList{"odt", "docx"};
    if (pdfExport) types = {"pdf"};
    else if (types.last() == editor->format()) types.swapItemsAt(0, 1);
    QStringList filters;
    for (const auto &type : types) filters << type.toUpper() + " (*." + type + ")";
    QFileDialog dialog(nullptr, pdfExport ? "Eksportuj PDF" : "Zapisz nową kopię");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setOption(QFileDialog::DontConfirmOverwrite);
    dialog.setNameFilters(filters);
    dialog.setDefaultSuffix(types.first());
    dialog.selectFile(editor->title());
    connect(&dialog, &QFileDialog::filterSelected, &dialog, [&](const QString &filter) {
        if (filters.contains(filter)) dialog.setDefaultSuffix(types.at(filters.indexOf(filter)));
    });
    if (!dialog.exec() || dialog.selectedFiles().isEmpty()) return false;
    const auto path = dialog.selectedFiles().first();
    const QFileInfo target(path);
    const auto format = target.suffix().toLower();
    if (!types.contains(format) || target.exists() || target.isSymLink()) {
        QMessageBox::warning(nullptr, "Zapisz nową kopię",
            "Wybierz wolną nazwę z rozszerzeniem " + types.join(" lub ") + ". Oryginał pozostanie bez zmian.");
        return false;
    }

    // A grant for a file alone may not include the adjacent staging area.
    // Ask for that exact directory only when required. Never fall back to
    // truncating the user's file or copying bytes directly into the target.
    const auto parent = target.absolutePath();
    QTemporaryDir probe(parent + "/.mz-check-XXXXXX");
    if (!probe.isValid()) {
        auto folder = QFileDialog::getExistingDirectory(nullptr,
            "Wybierz folder „" + target.dir().dirName() + "”, aby umożliwić bezpieczny zapis kopii", parent);
        if (folder.isEmpty() || QDir(folder).canonicalPath() != target.dir().canonicalPath()) return false;
    }
    return editor->saveSelectedCopy(path, format);
}
