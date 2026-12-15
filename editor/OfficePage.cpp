#include "OfficePage.h"
#include "FileStore.h"
#include "PlatformPaths.h"
#include "PdfDocument.h"

#include <QDateTime>
#include <QLoggingCategory>
#include <QDeadlineTimer>
#include <QUuid>
#include <algorithm>
#include <atomic>
#include <utility>

#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.hxx>

#include <QBuffer>
#include <QClipboard>
#include <QCursor>
#include <QImageReader>
#include <QMimeData>
#include <QDir>
#include <QGuiApplication>
#include <QInputMethod>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLocale>
#include <QRegularExpression>
#include <QSemaphore>

namespace {
Q_LOGGING_CATEGORY(engineTrace, "mz.engine", QtWarningMsg)
constexpr auto utf8 = "text/plain;charset=utf-8";
constexpr qreal twipsPerPixel = 1440.0 / 96.0;

QByteArray url(const QString &path)
{
    return QUrl::fromLocalFile(path).toEncoded();
}

QJsonObject searchOptions(const QString &query, bool backward, bool matchCase, bool words)
{
    // com.sun.star.util.SearchFlags.NORM_WORD_ONLY and
    // com.sun.star.i18n.TransliterationModules.IGNORE_CASE.
    return {
        {"SearchItem.SearchString", QJsonObject{{"type", "string"}, {"value", query}}},
        {"SearchItem.Backward", QJsonObject{{"type", "boolean"}, {"value", backward ? "true" : "false"}}},
        {"SearchItem.SearchFlags", QJsonObject{{"type", "long"}, {"value", words ? 16 : 0}}},
        {"SearchItem.TransliterateFlags", QJsonObject{{"type", "long"}, {"value", matchCase ? 0 : 1}}}
    };
}

QList<QRectF> rectangles(const QByteArray &list)
{
    QList<QRectF> result;
    for (const auto &rect : list.split(';')) {
        const auto parts = rect.split(',');
        if (parts.size() == 4 && parts.at(3).toInt() > 0)
            result.append(QRectF(parts[0].toInt(), parts[1].toInt(),
                                 parts[2].toInt(), parts[3].toInt()));
    }
    return result;
}

QList<QRectF> pages(lok::Office &office, lok::Document &doc)
{
    char *raw = doc.getPartPageRectangles();
    auto result = rectangles(raw);
    if (raw)
        office.freeMemory(raw);
    result.removeIf([](const QRectF &r) { return r.isEmpty(); });
    return result;
}

// com.sun.star.awt.Key and the VCL modifier bits.
int specialKey(int key)
{
    switch (key) {
    case Qt::Key_Down: return 1024;
    case Qt::Key_Up: return 1025;
    case Qt::Key_Left: return 1026;
    case Qt::Key_Right: return 1027;
    case Qt::Key_Home: return 1028;
    case Qt::Key_End: return 1029;
    case Qt::Key_PageUp: return 1030;
    case Qt::Key_PageDown: return 1031;
    case Qt::Key_Enter:
    case Qt::Key_Return: return 1280;
    case Qt::Key_Escape: return 1281;
    case Qt::Key_Tab: return 1282;
    case Qt::Key_Backspace: return 1283;
    case Qt::Key_Delete: return 1286;
    default: return 0;
    }
}

int modifiers(Qt::KeyboardModifiers mods)
{
    return (mods.testFlag(Qt::ShiftModifier) ? 0x1000 : 0)
        | (mods.testFlag(Qt::ControlModifier) ? 0x2000 : 0);
}
}

struct OfficePage::DocumentEvents : QObject
{
    explicit DocumentEvents(OfficePage *page)
        : QObject(page), marker(page->sheet() ? ".uno:Repaint" : ".uno:RefreshView") {}

    const QByteArray marker;
    bool queued = false;
    QSemaphore cellUpdates;
    QSemaphore processed;
    int outstanding = 0;
    QSemaphore replaced;
    int pendingReplacements = 0;
    std::atomic_bool found = false;
};

OfficePage::OfficePage(QQuickItem *parent) : QQuickItem(parent)
{
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(Qt::IBeamCursor);
    setFlag(ItemAcceptsInputMethod);
    setFlag(ItemHasContents);
    m_checkpoint.setInterval(20000);
    m_checkpoint.setSingleShot(true);
    connect(&m_checkpoint, &QTimer::timeout, this, &OfficePage::checkpoint);
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(16);
    connect(&m_refresh, &QTimer::timeout, this, &QQuickItem::polish);
    m_blinkTimer.setInterval(530);
    connect(&m_blinkTimer, &QTimer::timeout, this, [this] {
        m_blink = !m_blink;
        emit caretVisibleChanged();
    });
    connect(this, &QQuickItem::activeFocusChanged, this, &OfficePage::blinkReset);
    connect(this, &OfficePage::selectionChanged, this, &OfficePage::visibleHighlightsChanged);
}

OfficePage::~OfficePage()
{
    closeDocument();
}

void OfficePage::closeDocument()
{
    m_refresh.stop();
    if (m_doc)
        m_doc->registerCallback(nullptr, nullptr);
    m_doc.reset();
    m_events.reset();
    m_pdf.reset();
    m_work.reset();
    m_frames.clear();
    m_tiles.clear();
    m_renderArea = {};
    m_newPixels = true;
    m_blinkTimer.stop();
    m_checkpoint.stop();
}

QStringList OfficePage::files() const { return FileStore::files(); }
QStringList OfficePage::drafts() const { return FileStore::drafts(); }

bool OfficePage::open(const QString &name)
{
    if (name == ":home") {
        discardDraft();
        closeDocument();
        m_title.clear();
        m_headings.clear();
        emit headingsChanged();
        m_format.clear();
        m_file.clear();
        m_targetDirectory.clear();
        m_modified = false;
        m_sheet = false;
        m_pages.clear();
        m_selection.clear();
        m_cursor = {};
        m_paperWidth = 0;
        m_index = 0;
        emit pageNumberChanged();
        emit pagesChanged();
        emit selectionChanged();
        update();
        emit fileChanged();
        emit modifiedChanged();
        return true;
    }
    static const QMap<QString, QString> samples{
        {":plan", ":/editor/plan.fodt"}, {":blank", ":/editor/blank.fodt"},
        {":sheet", ":/editor/blank.fods"}, {":budget", ":/editor/budget.fods"},
        {":cells", ":/prototype/sample.fods"}
    };
    const bool sample = samples.contains(name);
    const bool draft = name.startsWith(":draft/");
    const auto source = sample ? samples.value(name) : FileStore::source(name);
    const QFileInfo info(source);
    if (source.isEmpty() || !info.isFile() || info.isSymLink()) {
        emit problem("Nie znaleziono pliku lub jest to dowiązanie.");
        return false;
    }
    std::unique_ptr<QFile> lease;
    if (draft && name.mid(7) != m_draft) {
        lease = FileStore::claimDraft(name.mid(7));
        if (!lease) {
            emit problem("Szkic jest używany w innym oknie lub nie można go zablokować.");
            return false;
        }
    }
    const auto suffix = info.suffix().toLower();
    const bool calc = suffix == "fods" || suffix == "ods" || suffix == "xlsx";
    const bool isPdf = suffix == "pdf";
    auto work = std::make_unique<QTemporaryDir>();
    const QString file = work->filePath("input." + suffix);
    if (!work->isValid() || !QFile::copy(source, file)
        || !QFile::setPermissions(file, QFile::ReadOwner | QFile::WriteOwner)) {
        emit problem("Nie udało się przygotować kopii roboczej.");
        return false;
    }
    if (!sample && !FileStore::validPackage(file, suffix)) {
        emit problem("Plik jest uszkodzony, zabezpieczony lub ma niewłaściwe rozszerzenie.");
        return false;
    }

    // Only replace the current session when its successor is ready.
    std::unique_ptr<PdfDocument> pdfFile;
    std::unique_ptr<lok::Document> next;
    QList<QRectF> layout;
    if (isPdf) {
        pdfFile = std::make_unique<PdfDocument>(file);
        layout = pdfFile->pages();
    } else {
        if (!m_office && m_profile.isValid()) {
#ifdef Q_OS_MACOS
            qCDebug(engineTrace) << "Preparing AppKit text services";
            prepareMacTextServices();
#endif
            qCDebug(engineTrace) << "Initializing LibreOfficeKit";
            m_office.reset(lok::lok_cpp_init(PlatformPaths::engine().constData(), url(m_profile.path())));
            qCDebug(engineTrace) << "LibreOfficeKit initialization returned";
        }
        if (!m_office) {
            emit problem("Nie udało się uruchomić LibreOfficeKit.");
            return false;
        }
        qCDebug(engineTrace) << "Loading document";
        next.reset(m_office->documentLoad(url(file)));
        if (!next || next->getDocumentType() != (calc ? LOK_DOCTYPE_SPREADSHEET : LOK_DOCTYPE_TEXT)) {
            emit problem("Nie można otworzyć tego dokumentu. Sprawdź jego format i zabezpieczenia.");
            return false;
        }
        qCDebug(engineTrace) << "Preparing document for rendering";
        next->initializeForRendering();
        qCDebug(engineTrace) << "Computing page layout";
        if (calc)
            layout.append(QRectF(0, 0, 72000, 108000));
        else
            layout = pages(*m_office, *next);
    }
    if (layout.isEmpty()) {
        emit problem("Brak stron do wyświetlenia. Sprawdź, czy plik wymaga hasła.");
        return false;
    }

    if (!draft || name.mid(7) != m_draft)
        discardDraft();
    closeDocument();
    m_work = std::move(work);
    m_doc = std::move(next);
    m_pdf = std::move(pdfFile);
    m_sheet = calc;
    m_address = calc ? "A1" : "";
    m_requestedAddress.clear();
    m_requestedTab.clear();
    m_formula.clear();
    m_tabs.clear();
    m_tab = 0;
    m_rows.clear();
    m_columns.clear();
    m_slashBoundary = true;
    m_targetDirectory.clear();
    m_file = sample || draft || name == ":import" ? "" : name;
    m_hash = m_file.isEmpty() ? QByteArray() : FileStore::digest(file);
    m_title = name == ":plan" ? "Plan na środę" : name == ":budget" ? "Budżet pracowni"
        : sample ? "Bez tytułu" : draft ? info.completeBaseName().section(" • ", 0, 0) : info.completeBaseName();
    m_format = sample ? (calc ? "ods" : "odt") : suffix;
    m_tools.clear();
    m_headings = FileStore::headings(file, suffix);
    emit headingsChanged();
    m_modified = draft;
    m_pending = false;
    m_draft = draft ? name.mid(7) : "";
    if (lease)
        m_lease = std::move(lease);
    m_selection.clear();
    m_cursor = {};
    m_cursorVisible = true;
    m_pages = layout;
    m_pdfMatch = -1;
    m_dragging = false;
    m_index = 0;
    emit pageNumberChanged();
    if (m_doc) {
        m_events = std::make_unique<DocumentEvents>(this);
        m_doc->registerCallback(callback, m_events.get());
        if (calc)
            refreshTabs();
    }
    updatePage();
    emit pagesChanged();
    emit fileChanged();
    emit opened();
    emit modifiedChanged();
    emit toolsChanged();
    emit cellChanged();
    emit tabsChanged();
    emit annotationsChanged();
    forceActiveFocus();
    return true;
}

bool OfficePage::goToHeading(int index)
{
    if (!m_doc || sheet() || index < 0 || index >= m_headings.size() || !finishInput())
        return false;
    const auto title = m_headings.at(index).toMap().value("title").toString();
    dispatch("JumpToMark", {{"Bookmark", QJsonObject{{"type", "string"}, {"value", title + "|outline"}}}}, false);
    return true;
}

bool OfficePage::finishInput()
{
    if (!m_doc || (!m_pending && !m_events->queued))
        return true;
    // LOK queues key, mouse and UNO events, but paste, setPart and saveAs
    // act immediately. A view refresh is a barrier with no document edits.
    // Do not process new Qt input while waiting for the engine thread.
    ++m_events->outstanding;
    m_doc->postUnoCommand(m_events->marker.constData(), nullptr, true);
    // A late reply after a timeout cannot satisfy a later request on its own.
    if (!m_events->processed.tryAcquire(m_events->outstanding, 5000)) {
        emit problem("Edytor nie potwierdził poprzedniej operacji. Spróbuj ponownie.");
        return false;
    }
    m_events->outstanding = 0;
    m_events->queued = false;
    return true;
}

bool OfficePage::syncSheet(FormulaState expected)
{
    if (!sheet() || !finishInput()) return false;
    // Repaint is a barrier for edits, but Calc can deliver the new cell
    // address and formula afterwards. Only drain this document's callbacks,
    // never user input or a nested UI event loop.
    const auto address = std::exchange(m_requestedAddress, QString());
    QDeadlineTimer deadline(1000);
    do {
        m_events->cellUpdates.tryAcquire(m_events->cellUpdates.available());
        QCoreApplication::sendPostedEvents(m_events.get(), QEvent::MetaCall);
        if ((address.isEmpty() || m_address == address)
            && (expected == FormulaState::Any
                || (expected == FormulaState::Empty && m_formula.isEmpty())
                || (expected == FormulaState::Suggestion && m_formula.startsWith('='))))
            return true;
    } while (m_events->cellUpdates.tryAcquire(1, deadline));
    emit problem("Brak potwierdzenia bieżącej komórki. Spróbuj ponownie.");
    return false;
}

bool OfficePage::writeFile(const QString &path, const QString &format, QVariantList &outline)
{
    if (pdf())
        return format == "pdf" && m_pdf->save(path);
    if (!m_doc || !m_doc->saveAs(url(path), format.toLatin1()))
        return false;
    // Inspect the private staged copy. Only publish its outline once the
    // storage transaction succeeds, never on a failed or conflicting save.
    outline = FileStore::headings(path, format);
    return true;
}

bool OfficePage::saveCopy(const QString &name, const QString &format)
{
    const auto file = FileStore::outputName(name, format);
    if (file.isEmpty()) {
        emit problem("Podaj krótszą nazwę pliku bez ścieżki.");
        return false;
    }
    return publish(file, format, false);
}

bool OfficePage::save()
{
    return canSave() && publish(m_file, m_format, true, m_targetDirectory);
}

#ifdef Q_OS_MACOS
bool OfficePage::saveSelectedCopy(const QString &path, const QString &format)
{
    const QFileInfo target(path);
    const auto name = target.fileName();
    // Keep the path authorized by the save panel, including an uppercase extension.
    const auto normalized = FileStore::outputName(name, format);
    if (!target.isAbsolute() || normalized.isEmpty() || normalized.compare(name, Qt::CaseInsensitive) != 0) {
        emit problem("Wybierz prawidłową nazwę i rozszerzenie pliku.");
        return false;
    }
    const auto dir = target.absolutePath();
    return publish(name, format, false, dir == QDir(PlatformPaths::documents()).absolutePath() ? QString() : dir);
}
#endif

bool OfficePage::publish(const QString &name, const QString &format, bool overwrite, const QString &directory)
{
    if (!ready() || (format != "pdf" && (pdf() || (sheet() ? format != "ods" && format != "xlsx"
                                                            : format != "odt" && format != "docx"))))
        return false;
    if (!finishInput())
        return false;
    QVariantList outline;
    const auto error = FileStore::publish(name, overwrite ? m_hash : QByteArray(),
        [&](const QString &path) { return writeFile(path, format, outline); }, directory);
    if (!error.isEmpty()) {
        emit problem(error);
        return false;
    }
    if (format != "pdf" || pdf()) {
        discardDraft();
        if (m_headings != outline) {
            m_headings = outline;
            emit headingsChanged();
        }
        m_file = name;
        m_targetDirectory = directory;
        m_hash = FileStore::digest(QDir(directory.isEmpty() ? PlatformPaths::documents() : directory).filePath(name));
        m_format = format;
        m_title = QFileInfo(name).completeBaseName();
        m_modified = false;
        emit fileChanged();
        emit modifiedChanged();
    }
    emit saved(name);
    return true;
}

bool OfficePage::checkpoint()
{
    if (!m_modified || !m_pending || !ready() || !finishInput())
        return false;
    if (m_draft.isEmpty()) {
        m_draft = m_title.left(36) + " • " + QDateTime::currentDateTime().toString("dd.MM.yyyy HH.mm")
            + " " + QUuid::createUuid().toString(QUuid::Id128).left(12) + "." + m_format;
    }
    if (!m_lease)
        m_lease = FileStore::claimDraft(m_draft);
    if (!m_lease) {
        emit problem("Nie można zablokować szkicu. Zapisz dokument ręcznie.");
        return false;
    }
    QVariantList outline;
    const auto error = FileStore::checkpoint(m_draft,
        [&](const QString &path) { return writeFile(path, m_format, outline); });
    if (!error.isEmpty()) {
        emit problem("Błąd kopii awaryjnej. Zapisz dokument ręcznie.");
        return false;
    }
    m_pending = false;
    if (m_headings != outline) {
        m_headings = outline;
        emit headingsChanged();
    }
    emit checkpointSaved();
    return true;
}

void OfficePage::discardDraft()
{
    m_checkpoint.stop();
    m_pending = false;
    if (m_lease)
        FileStore::removeDraft(m_draft);
    m_lease.reset();
    m_draft.clear();
}

void OfficePage::findText(const QString &text, bool backward, bool matchCase, bool words)
{
    if (pdf() && !text.isEmpty()) {
        int index = m_index;
        const auto match = m_pdf->search(index, text, backward, matchCase, words);
        m_selection.clear();
        if (!match.isEmpty())
            m_selection.append(match);
        m_cursor = match;
        m_pdfMatch = match.isEmpty() ? -1 : index;
        emit caretChanged();
        if (!match.isEmpty()) {
            emit revealCaret();
            setPageIndex(index);
        }
        emit selectionChanged();
        emit searchResult(text, !match.isEmpty());
        return;
    }
    if (!m_doc || text.isEmpty())
        return;
    auto arguments = searchOptions(text, backward, matchCase, words);
    arguments["SearchItem.Command"] = QJsonObject{{"type", "unsigned short"}, {"value", "0"}};
    m_doc->postUnoCommand(".uno:ExecuteSearch", QJsonDocument(arguments).toJson(QJsonDocument::Compact));
    m_events->queued = true;
}

bool OfficePage::replaceSelection(const QString &text, const QString &replacement, bool matchCase)
{
    if (!m_doc || sheet() || text.isEmpty()
        || selectedText().compare(text, matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive) != 0)
        return false;
    if (replacement.isEmpty()) {
        key(0, 1286);
        changed();
    } else {
        insert(replacement);
    }
    return true;
}

bool OfficePage::replaceAll(const QString &text, const QString &replacement, bool matchCase, bool words)
{
    if (!m_doc || sheet() || text.isEmpty() || !finishInput())
        return false;
    auto args = searchOptions(text, false, matchCase, words);
    args["SearchItem.Command"] = QJsonObject{{"type", "unsigned short"}, {"value", "3"}};
    args["SearchItem.ReplaceString"] = QJsonObject{{"type", "string"}, {"value", replacement}};
    // A single native replace-all keeps formatting and can be undone in one step.
    ++m_events->pendingReplacements;
    m_doc->postUnoCommand(".uno:ExecuteSearch", QJsonDocument(args).toJson(QJsonDocument::Compact), true);
    if (!m_events->replaced.tryAcquire(m_events->pendingReplacements, 5000)) {
        changed();
        emit problem("Brak potwierdzenia zamiany. Sprawdź treść przed kolejną zmianą.");
        return false;
    }
    m_events->pendingReplacements = 0;
    if (!m_events->found) {
        emit searchResult(text, false);
        return false;
    }
    changed();
    return true;
}

void OfficePage::blinkReset()
{
    m_blink = true;
    if (hasActiveFocus() && m_doc && !sheet() && m_selection.isEmpty())
        m_blinkTimer.start();
    else
        m_blinkTimer.stop();
    emit caretVisibleChanged();
}

void OfficePage::callback(int type, const char *payload, void *context)
{
    // The engine calls us from its own thread. Queued work belongs to this
    // document's QObject and is dropped when we switch to another document.
    auto *events = static_cast<DocumentEvents *>(context);
    if (type == LOK_CALLBACK_UNO_COMMAND_RESULT) {
        const auto result = QJsonDocument::fromJson(payload).object();
        const auto name = result["commandName"].toString();
        if (name.toUtf8() == events->marker) {
            events->processed.release();
            return;
        }
        if (name == ".uno:ExecuteSearch") {
            events->found = result["success"].toBool();
            events->replaced.release();
            return;
        }
    }
    QMetaObject::invokeMethod(events, [events, type, data = QByteArray(payload)] {
        static_cast<OfficePage *>(events->parent())->handleEvent(type, data);
    }, Qt::QueuedConnection);
    if (type == LOK_CALLBACK_CELL_FORMULA || type == LOK_CALLBACK_CELL_ADDRESS)
        events->cellUpdates.release();
}

void OfficePage::handleEvent(int type, const QByteArray &payload)
{
    if (sheet() && sheetEvent(type, payload))
        return;
    switch (type) {
    case LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR: {
        const auto rect = payload.startsWith('{')
            ? QJsonDocument::fromJson(payload).object()["rectangle"].toString().toLatin1() : payload;
        const auto before = m_cursor;
        m_cursor = rectangles(rect).value(0);
        blinkReset();
        emit caretChanged();
        if (before != m_cursor && !m_cursor.isNull()) {
            emit revealCaret();
            setPageIndex(cursorPage());
        }
        QGuiApplication::inputMethod()->update(Qt::ImCursorRectangle);
        if (m_refresh.isActive()) {
            m_refresh.stop();
            polish();
        }
        return;
    }
    case LOK_CALLBACK_CURSOR_VISIBLE:
        m_cursorVisible = payload != "false";
        emit caretVisibleChanged();
        return;
    case LOK_CALLBACK_TEXT_SELECTION:
        m_selection = rectangles(payload);
        emit selectionChanged();
        blinkReset();
        return;
    case LOK_CALLBACK_TABLE_SELECTED: {
        if (sheet()) return;
        const auto info = QJsonDocument::fromJson(payload).object();
        const bool inside = info.contains("columns") || info.contains("rows");
        if (m_tools.value("InTable").toBool() != inside) {
            m_tools["InTable"] = inside;
            emit toolsChanged();
        }
        return;
    }
    case LOK_CALLBACK_SEARCH_NOT_FOUND:
        emit searchResult(QString::fromUtf8(payload), false);
        return;
    case LOK_CALLBACK_SEARCH_RESULT_SELECTION:
        emit searchResult(QJsonDocument::fromJson(payload).object()["searchString"].toString(), true);
        return;
    case LOK_CALLBACK_STATE_CHANGED: {
        auto parts = payload.split('=');
        if (parts.size() != 2 || !parts[0].startsWith(".uno:"))
            return;
        const QString tool = QString::fromUtf8(parts[0].mid(5));
        if (tool == "StateWordCount" && !sheet()) {
            // Writer supplies the counts for either the document or the active
            // selection. The bundled engine runs with the en-US interface.
            static const QRegularExpression counts(
                R"(^(Selected: )?([0-9,]+) words?, ([0-9,]+) characters?$)");
            const auto match = counts.match(QString::fromUtf8(parts[1]));
            if (match.hasMatch()) {
                const QLocale pl(QLocale::Polish, QLocale::Poland);
                const auto display = [&](int i) {
                    return pl.toString(match.captured(i).remove(',').toLongLong());
                };
                m_tools["WordCount"] = display(2);
                m_tools["CharCount"] = display(3);
                m_tools["CountSelection"] = !match.captured(1).isEmpty();
            } else {
                m_tools.remove("WordCount");
                m_tools.remove("CharCount");
                m_tools.remove("CountSelection");
            }
            emit toolsChanged();
            return;
        }
        if (tool == "FontHeight" || tool == "CharFontName" || tool == "StyleApply") {
            m_tools[tool] = QString::fromUtf8(parts[1]);
            emit toolsChanged();
        }
        if (tool == "Bold" || tool == "Italic" || tool == "Underline" || tool == "Undo"
            || tool == "Redo" || tool == "DefaultBullet" || tool == "DefaultNumbering"
            || tool == "AlignLeft" || tool == "AlignRight" || tool == "AlignHorizontalCenter" || tool == "LeftPara"
            || tool == "CenterPara" || tool == "RightPara" || tool == "JustifyPara") {
            m_tools[tool] = (parts[1] == "true" || parts[1] == "enabled");
            emit toolsChanged();
        }
        return;
    }
    case LOK_CALLBACK_DOCUMENT_SIZE_CHANGED: {
        const auto layout = pages(*m_office, *m_doc);
        if (!layout.isEmpty() && layout != m_pages) {
            const bool missingCursor = cursorPage() < 0;
            m_pages = layout;
            setPageIndex(qMin(m_index, pageCount() - 1));
            updatePage();
            if (missingCursor && cursorPage() >= 0) {
                emit revealCaret();
                setPageIndex(cursorPage());
            }
            emit pagesChanged();
        }
        return;
    }
    case LOK_CALLBACK_UNO_COMMAND_RESULT:
        if (sheet() && m_tabs.size() != m_doc->getParts())
            refreshTabs();
        m_refresh.stop();
        polish();
        return;
    case LOK_CALLBACK_INVALIDATE_TILES:
        polish();
        return;
    default:
        return;
    }
}

void OfficePage::changed()
{
    if (!m_modified) {
        m_modified = true;
        emit modifiedChanged();
    }
    m_pending = true;
    if (!m_checkpoint.isActive())
        m_checkpoint.start();
    if (pdf()) {
        polish();
        emit annotationsChanged();
        return;
    }
    // Some edits leave the caret in place and send no tile invalidation.
    if (!m_refresh.isActive())
        m_refresh.start();
}

void OfficePage::dispatch(const QString &name, const QJsonObject &args, bool edit)
{
    if (!m_doc)
        return;
    forceActiveFocus();
    const QByteArray json = QJsonDocument(args).toJson(QJsonDocument::Compact);
    m_requestedAddress.clear();
    m_doc->postUnoCommand((".uno:" + name).toUtf8(), args.isEmpty() ? nullptr : json.constData(), edit);
    m_events->queued = true;
    if (edit)
        changed();
}

void OfficePage::command(const QString &name)
{
    dispatch(name, {}, name != "SelectAll");
}

void OfficePage::apply(const QString &action, const QString &value)
{
    auto arg = [](const QString &type, const QString &v) {
        return QJsonObject{{"type", type}, {"value", v}};
    };
    if (action == "style" && !sheet())
        dispatch("StyleApply", {{"Style", arg("string", value)}, {"FamilyName", arg("string", "ParagraphStyles")}});
    else if (action == "font")
        dispatch("CharFontName", {{"CharFontName.FamilyName", arg("string", value)}});
    else if (action == "size" && value.toDouble() >= 5 && value.toDouble() <= 120)
        dispatch("FontHeight", {{"FontHeight.Height", arg("float", value)}});
    else if (action == "color") {
        const QColor color(value);
        if (!color.isValid())
            return;
        const QString tool = sheet() ? "Color" : "FontColor";
        dispatch(tool, {{tool, arg("long", QString::number(color.rgb() & 0x00ffffff))}});
    }
}

void OfficePage::pastePicture(QImage image)
{
    if (!m_doc || sheet())
        return;
    if (image.isNull()) {
        emit problem("Nie można odczytać obrazu. Wybierz plik PNG lub JPEG.");
        return;
    }
    if (image.width() > 2000 || image.height() > 2400)
        image = image.scaled(2000, 2400, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const int density = qRound(qMax(96., image.width() * 96. / (paperWidth() * 0.72)) / 0.0254);
    image.setDotsPerMeterX(density);
    image.setDotsPerMeterY(density);
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    if (!finishInput()) return;
    if (!image.save(&buffer, "PNG") || !m_doc->paste("image/png", data.constData(), data.size())) {
        emit problem("Wstawienie obrazu nie powiodło się.");
        return;
    }
    forceActiveFocus();
    changed();
}

void OfficePage::insertPicture()
{
    const auto path = PlatformPaths::incoming();
    if (path.isEmpty()) return;
    const auto files = QDir(path).entryList({"image.png", "image.jpg", "image.jpeg"},
                                                 QDir::Files | QDir::NoSymLinks);
    if (files.size() != 1)
        return;
    QImageReader reader(path + files.first());
    reader.setAutoTransform(true);
    pastePicture(reader.read());
}

void OfficePage::insertTable(int rows, int columns)
{
    if (!sheet() && rows >= 1 && rows <= 30 && columns >= 1 && columns <= 12)
        dispatch("InsertTable", {
            {"Rows", QJsonObject{{"type", "unsigned short"}, {"value", QString::number(rows)}}},
            {"Columns", QJsonObject{{"type", "unsigned short"}, {"value", QString::number(columns)}}}
        });
}

QString OfficePage::selectedText() const
{
    if (!m_doc || (!sheet() && m_selection.isEmpty()))
        return {};
    char *text = m_doc->getTextSelection(utf8);
    const auto result = QString::fromUtf8(text);
    if (text)
        m_office->freeMemory(text);
    return result;
}

void OfficePage::key(int character, int code)
{
    m_requestedAddress.clear();
    m_doc->postKeyEvent(LOK_KEYEVENT_KEYINPUT, character, code);
    m_doc->postKeyEvent(LOK_KEYEVENT_KEYUP, character, code);
    m_events->queued = true;
}

void OfficePage::insert(const QString &text)
{
    if (text.isEmpty() || !m_doc)
        return;
    m_slashBoundary = text.back().isSpace();
    if (!sheet() && text.size() == 1 && text[0].isPrint()) {
        key(text[0].unicode(), 0);
    } else {
        if (!finishInput()) return;
        const auto data = text.toUtf8();
        if (!m_doc->paste(utf8, data.constData(), data.size())) {
            emit problem("Nie udało się wkleić tekstu.");
            return;
        }
    }
    changed();
}

void OfficePage::typeSlash(const QString &query)
{
    if (!m_doc || sheet())
        return;
    // Keep a dismissed command in the same LOK event queue as the keys
    // around it. A synchronous paste can overtake a pending Return.
    forceActiveFocus();
    const QString text = "/" + query;
    if (text.size() > 64 || !std::all_of(text.cbegin(), text.cend(), [](QChar c) { return c.isPrint(); })) {
        insert(text);
        return;
    }
    for (QChar c : text)
        key(c.unicode(), 0);
    m_slashBoundary = text.back().isSpace();
    changed();
}

void OfficePage::keyPressEvent(QKeyEvent *event)
{
    if (pdf()) {
        switch (event->key()) {
        case Qt::Key_Home: goToPage(1); return;
        case Qt::Key_End: goToPage(pageCount()); return;
        case Qt::Key_PageDown: case Qt::Key_Right: turnPage(1); return;
        case Qt::Key_PageUp: case Qt::Key_Left: turnPage(-1); return;
        }
    }
    if (!m_doc) {
        event->ignore();
        return;
    }
    if (event->modifiers() == Qt::ControlModifier
        && (event->key() == Qt::Key_PageDown || event->key() == Qt::Key_PageUp)) {
        const int delta = event->key() == Qt::Key_PageDown ? 1 : -1;
        if (sheet()) setSheet(m_tab + delta);
        else turnPage(delta);
        return;
    }
    if (sheet() && event->key() == Qt::Key_F2) {
        emit editCell(m_formula, false);
        return;
    }
    if (sheet() && event->key() == Qt::Key_Equal && event->modifiers() == Qt::AltModifier) {
        autoSum();
        return;
    }
    if (sheet() && event->modifiers() == Qt::ControlModifier
        && (event->key() == Qt::Key_D || event->key() == Qt::Key_R)) {
        fillRange(event->key() == Qt::Key_D);
        return;
    }
    if (!sheet() && event->modifiers() == Qt::ControlModifier) {
        switch (event->key()) {
        case Qt::Key_L: command("LeftPara"); return;
        case Qt::Key_E: command("CenterPara"); return;
        case Qt::Key_R: command("RightPara"); return;
        case Qt::Key_J: command("JustifyPara"); return;
        }
    }
    if (!sheet() && event->modifiers() == (Qt::ControlModifier | Qt::AltModifier)
        && event->key() >= Qt::Key_1 && event->key() <= Qt::Key_3) {
        apply("style", "Heading " + QString::number(event->key() - Qt::Key_0));
        return;
    }
    if (!sheet() && event->modifiers() == Qt::ControlModifier
        && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        command("InsertPagebreak");
        m_slashBoundary = true;
        return;
    }
    if (event->matches(QKeySequence::SelectAll)) {
        // Writer must process Ctrl+A after all previously queued keystrokes.
        constexpr int vclKeyA = 512;
        if (sheet()) command("SelectAll");
        else key(0, modifiers(Qt::ControlModifier) | vclKeyA);
    } else if (event->matches(QKeySequence::Undo)) command("Undo");
    else if (event->matches(QKeySequence::Redo)) command("Redo");
    else if (event->matches(QKeySequence::Bold)) command("Bold");
    else if (event->matches(QKeySequence::Italic)) command("Italic");
    else if (event->matches(QKeySequence::Underline)) command("Underline");
    else if (event->matches(QKeySequence::Paste)) {
        const auto *clip = QGuiApplication::clipboard();
        if (!sheet() && clip->mimeData() && clip->mimeData()->hasImage())
            pastePicture(clip->image());
        else
            insert(clip->text());
    }
    else if (event->matches(QKeySequence::Copy) || event->matches(QKeySequence::Cut)) {
        const auto text = selectedText();
        if (text.isEmpty())
            return;
        QGuiApplication::clipboard()->setText(text);
        if (event->matches(QKeySequence::Cut)) {
            key(0, 1286);
            changed();
        }
    } else if (int code = specialKey(event->key())) {
        m_slashBoundary = code == 1280 || code == 1282 || code == 1028 || code == 1283;
        if (sheet() && code == 1283)
            code = 1286;
        // A queued Home/End key can leave the old range selected when
        // Return follows immediately after formatting. Move it explicitly.
        if (!sheet() && !m_selection.isEmpty() && event->modifiers() == Qt::NoModifier
            && (event->key() == Qt::Key_Home || event->key() == Qt::Key_End)) {
            dispatch(event->key() == Qt::Key_Home ? "GoToStartOfLine" : "GoToEndOfLine", {}, false);
            m_selection.clear();
            emit selectionChanged();
        } else {
            key(0, code | modifiers(event->modifiers()));
        }
        if (code >= 1280 && code != 1281 && (!sheet() || code == 1286))
            changed();
    } else if (!event->text().isEmpty() && (event->text()[0].isPrint() || event->text()[0].isHighSurrogate())) {
        if (sheet())
            emit editCell(event->text(), true);
        else if (event->text() == "/" && m_slashBoundary && m_selection.isEmpty())
            emit slashRequested();
        else
            insert(event->text());
    } else {
        event->ignore();
    }
}

void OfficePage::inputMethodEvent(QInputMethodEvent *event)
{
    if (sheet() && !event->commitString().isEmpty())
        emit editCell(event->commitString(), true);
    else if (event->commitString() == "/" && m_slashBoundary && m_selection.isEmpty())
        emit slashRequested();
    else
        insert(event->commitString());
    event->accept();
}

QVariant OfficePage::inputMethodQuery(Qt::InputMethodQuery query) const
{
    if (query == Qt::ImCursorRectangle)
        return caret();
    if (query == Qt::ImEnabled)
        return ready();
    return QQuickItem::inputMethodQuery(query);
}

void OfficePage::mouse(QMouseEvent *event, int type, int clicks)
{
    if (!m_doc)
        return;
    forceActiveFocus();
    const int index = viewPage(event->position().y());
    const auto frame = paper(index + 1);
    if (type == LOK_MOUSEEVENT_MOUSEBUTTONDOWN) {
        m_dragging = frame.contains(event->position());
        if (m_dragging) setPageIndex(index);
    }
    if (!m_dragging || index < 0) return;
    if (type == LOK_MOUSEEVENT_MOUSEBUTTONUP) m_dragging = false;
    auto offset = event->position() - frame.topLeft();
    offset.setX(qBound(0., offset.x(), frame.width()));
    offset.setY(qBound(0., offset.y(), frame.height()));
    const auto pos = m_pages[index].topLeft() + offset * (twipsPerPixel / m_zoom);
    m_requestedAddress.clear();
    m_doc->postMouseEvent(type, qRound(pos.x()), qRound(pos.y()), clicks, 1, modifiers(event->modifiers()));
    m_events->queued = true;
}

void OfficePage::mousePressEvent(QMouseEvent *event)
{
    m_slashBoundary = true;
    m_clicks = 1;
    mouse(event, LOK_MOUSEEVENT_MOUSEBUTTONDOWN, m_clicks);
}

void OfficePage::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (sheet()) {
        emit editCell(m_formula, false);
        return;
    }
    m_clicks = 2;
    mouse(event, LOK_MOUSEEVENT_MOUSEBUTTONDOWN, m_clicks);
}

void OfficePage::mouseMoveEvent(QMouseEvent *event)
{
    mouse(event, LOK_MOUSEEVENT_MOUSEMOVE, m_clicks);
}

void OfficePage::mouseReleaseEvent(QMouseEvent *event)
{
    mouse(event, LOK_MOUSEEVENT_MOUSEBUTTONUP, m_clicks);
}
