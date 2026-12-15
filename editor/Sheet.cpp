#include "OfficePage.h"

#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.hxx>

#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QRegularExpression>

namespace {
struct Cell {
    int column = 0;
    int row = 0;

    static Cell parse(const QString &address)
    {
        static const QRegularExpression valid(R"(^([A-Z]{1,3})([1-9][0-9]{0,6})$)");
        const auto match = valid.match(address);
        if (!match.hasMatch()) return {};
        int col = 0;
        for (auto c : match.capturedView(1))
            col = col * 26 + c.unicode() - 'A' + 1;
        return {col, match.captured(2).toInt()};
    }

    bool valid() const { return column > 0 && column <= 16384 && row > 0 && row <= 1048576; }

    QString address() const
    {
        QString letters;
        for (int n = column; n > 0; n = (n - 1) / 26)
            letters.prepend(QChar('A' + (n - 1) % 26));
        return letters + QString::number(row);
    }
};

// Calc supplies both aggregates using the cell types and formula results.
// Never infer numbers from the displayed or copied text of a range.
QString rangeSummary(const QString &state)
{
    const QLocale locale(QLocale::Polish, QLocale::Poland);
    QStringList values;
    for (const auto &item : state.split(';')) {
        const auto key = item.section(':', 0, 0).trimmed();
        const auto raw = item.section(':', 1).trimmed();
        if (raw.isEmpty() || (key != "Average" && key != "Sum"))
            continue;
        bool ok = false;
        const double number = QLocale::c().toDouble(raw, &ok);
        const auto text = ok ? locale.toString(number, 'g', 12) : raw;
        if (key == "Sum") values.prepend("Suma " + text);
        else values.append("Średnia " + text);
    }
    return values.join("   ·   ");
}

QVariantList sections(const QJsonArray &array)
{
    QVariantList result;
    int previous = 0;
    for (int i = 0; i < array.size(); ++i) {
        const auto item = array[i].toObject();
        const int edge = item["size"].toInt();
        if (i && edge > previous) {
            result.append(QVariantMap{{"label", item["text"].toVariant().toString()},
                                      {"start", previous}, {"extent", edge - previous}});
        }
        previous = edge;
    }
    return result;
}
}

void OfficePage::refreshTabs()
{
    QStringList names;
    const int count = m_doc->getParts();
    for (int i = 0; i < count; ++i) {
        char *name = m_doc->getPartName(i);
        names.append(QString::fromUtf8(name));
        if (name)
            m_office->freeMemory(name);
    }
    m_tab = m_doc->getPart();
    m_tabs = names;
    emit tabsChanged();
}

void OfficePage::setSheet(int number)
{
    if (!sheet() || number < 0 || number >= m_tabs.size() || number == m_tab)
        return;
    forceActiveFocus();
    if (!finishInput()) return;
    m_requestedAddress.clear();
    m_doc->setPart(number);
    m_selection.clear();
    emit selectionChanged();
    refreshTabs();
    resizeSheet();
    polish();
}

void OfficePage::addSheet()
{
    if (!sheet())
        return;
    int n = m_tabs.size() + 1;
    QString name;
    do {
        name = "Arkusz " + QString::number(n++);
    } while (m_tabs.contains(name, Qt::CaseInsensitive));
    dispatch("Insert", {{"Name", QJsonObject{{"type", "string"}, {"value", name}}},
                        {"Index", QJsonObject{{"type", "short"}, {"value", m_tabs.size() + 1}}}});
}

QString OfficePage::renameSheet(const QString &requested)
{
    if (!sheet() || m_tab < 0 || m_tab >= m_tabs.size())
        return "Otwórz arkusz.";
    const auto name = requested.trimmed();
    if (name.isEmpty() || name.size() > 31)
        return "Wpisz nazwę o długości od 1 do 31 znaków.";
    if (name.startsWith('\'') || name.endsWith('\''))
        return "Apostrof nie może być pierwszym ani ostatnim znakiem nazwy.";
    for (const auto c : name) {
        if (QStringLiteral("[]:*?/\\").contains(c) || c.category() == QChar::Other_Control)
            return "Nazwa zawiera niedozwolony znak. Unikaj nawiasów kwadratowych, dwukropka, gwiazdki, pytajnika i ukośników.";
    }
    if (m_tabs[m_tab] == name) return {};
    for (int i = 0; i < m_tabs.size(); ++i)
        if (i != m_tab && m_tabs.at(i).compare(name, Qt::CaseInsensitive) == 0)
            return "Karta o tej nazwie już istnieje.";
    m_requestedTab = name;
    dispatch("Name", {{"Name", QJsonObject{{"type", "string"}, {"value", name}}},
                      {"Index", QJsonObject{{"type", "short"}, {"value", m_tab + 1}}}});
    return {};
}

void OfficePage::fillRange(bool down)
{
    if (!sheet()) return;
    static const QRegularExpression range(R"(^([A-Z]+)([0-9]+):([A-Z]+)([0-9]+)$)");
    const auto match = range.match(m_address);
    const int axis = down ? 2 : 1;
    if (!match.hasMatch() || match.captured(axis) == match.captured(axis + 2)) {
        emit problem(down ? "Zaznacz zakres obejmujący co najmniej dwa wiersze."
                          : "Zaznacz zakres obejmujący co najmniej dwie kolumny.");
        return;
    }
    dispatch(down ? "FillDown" : "FillRight");
}

bool OfficePage::goTo(const QString &reference)
{
    if (!sheet())
        return false;
    const auto range = reference.trimmed().toUpper();
    const auto parts = range.split(':');
    if (parts.size() > 2)
        return false;
    for (const auto &point : parts)
        if (!Cell::parse(point).valid())
            return false;
    dispatch("GoToCell", {{"ToPoint", QJsonObject{{"type", "string"}, {"value", range}}}}, false);
    m_requestedAddress = range;
    return true;
}

void OfficePage::autoSum()
{
    if (!syncSheet()) return;
    const auto source = m_address;
    const auto cells = source.split(':');
    const auto first = Cell::parse(cells.first());
    const auto last = Cell::parse(cells.last());
    if (cells.size() > 2 || !first.valid() || !last.valid()
        || (first.row != last.row && first.column != last.column)) {
        emit problem("Zaznacz jeden wiersz, jedną kolumnę lub pustą komórkę na wynik.");
        return;
    }
    const bool range = cells.size() == 2;
    Cell target = first;
    if (range) {
        if (first.column == last.column) target.row = qMax(first.row, last.row) + 1;
        else target.column = qMax(first.column, last.column) + 1;
        if (!target.valid()) {
            emit problem("Za zaznaczeniem nie ma miejsca na wynik.");
            return;
        }
        if (!goTo(target.address()) || !syncSheet()) return;
    }
    if (m_address != target.address() || !m_formula.isEmpty() || !selectedText().isEmpty()) {
        if (range) goTo(source);
        emit problem("Suma wymaga pustej komórki. Sprawdź miejsce na wynik w " + target.address() + ".");
        return;
    }

    QString proposal;
    if (range) {
        // Calc can skip subtotals or insert several formulas when given a
        // selection. Honour the exact extent the user explicitly selected.
        proposal = "=SUM(" + source + ")";
    } else {
        // On a single empty cell Calc enters its own formula editor. Ask it
        // for its suggestion, then leave native edit mode without committing.
        dispatch("AutoSum", {}, false);
        const bool ready = syncSheet(FormulaState::Suggestion);
        proposal = m_formula;
        key(0, 1281); // Escape
        if (!syncSheet(FormulaState::Empty) || !ready) return;
        if (m_address != source || !m_formula.isEmpty()) {
            emit problem("Nie udało się przygotować sumy. Sprawdź bieżącą komórkę.");
            return;
        }
        if (!proposal.startsWith('=') || proposal == "=SUM()") {
            emit problem("Nie znaleziono liczb obok komórki. Zaznacz zakres do zsumowania.");
            return;
        }
    }
    emit editCell(proposal, true);
}

bool OfficePage::setCell(const QString &value, int direction, bool edit)
{
    if (!sheet())
        return false;
    if (edit) {
        if (!finishInput()) return false;
        if (value.isEmpty()) {
            key(0, 1286);
        } else {
            const auto data = value.toUtf8();
            if (!m_doc->paste("text/plain;charset=utf-8", data.constData(), data.size())) {
                emit problem("Nie udało się wpisać wartości do komórki.");
                return false;
            }
        }
        changed();
    }
    if (direction == 1) key(0, 1024);
    if (direction == 2) key(0, 1027);
    if (direction == -1) key(0, 1025);
    if (direction == -2) key(0, 1026);
    return true;
}

void OfficePage::updateHeaders()
{
    // Calc reports row/column boundaries in logical pixels at the client zoom.
    const auto visible = m_viewport.intersected(boundingRect());
    if (visible.isEmpty())
        return;
    const double ratio = 15.0 / m_zoom;
    const auto cmd = QString(".uno:ViewRowColumnHeaders?x=%1&y=%2&width=%3&height=%4")
        .arg(qFloor(visible.left() * ratio)).arg(qFloor(visible.top() * ratio))
        .arg(qCeil(visible.width() * ratio)).arg(qCeil(visible.height() * ratio));
    char *raw = m_doc->getCommandValues(cmd.toUtf8());
    if (!raw)
        return;
    const auto data = QJsonDocument::fromJson(raw).object();
    m_office->freeMemory(raw);
    auto rows = sections(data["rows"].toArray());
    auto columns = sections(data["columns"].toArray());
    if (m_columns != columns || m_rows != rows) {
        m_columns = std::move(columns);
        m_rows = std::move(rows);
        emit headersChanged();
    }
}

void OfficePage::resizeSheet()
{
    long w = 0, h = 0;
    m_doc->getDocumentSize(&w, &h);
    QSizeF size(qMax(72000., qMax(double(w), m_cursor.right() + 18000)),
                qMax(108000., qMax(double(h), m_cursor.bottom() + 15000)));
    if (m_pages[0].size() != size) {
        m_pages[0].setSize(size);
        // Calc grows its virtual canvas while scrolling. The logical cursor
        // has not moved and must not pull the viewport back to the selection.
        setImplicitSize(size.width() * m_zoom / 15., size.height() * m_zoom / 15.);
        polish();
        emit pagesChanged();
    }
}

bool OfficePage::sheetEvent(int type, const QByteArray &payload)
{
    switch (type) {
    case LOK_CALLBACK_STATE_CHANGED:
        if (payload.startsWith(".uno:StateTableCell=")) {
            m_tools["RangeSummary"] = rangeSummary(QString::fromUtf8(payload).section('=', 1));
            emit toolsChanged();
            return true;
        }
        return false;
    case LOK_CALLBACK_UNO_COMMAND_RESULT: {
        const auto cmd = QJsonDocument::fromJson(payload).object()["commandName"].toString();
        if (cmd == ".uno:Name") {
            refreshTabs();
            if (!m_requestedTab.isEmpty() && !m_tabs.contains(m_requestedTab))
                emit problem("Nie udało się zmienić nazwy karty. Sprawdź ochronę arkusza.");
            m_requestedTab.clear();
            polish();
            return true;
        }
        if (cmd == ".uno:Undo" || cmd == ".uno:Redo") refreshTabs();
        return false;
    }
    case LOK_CALLBACK_CELL_CURSOR: {
        const auto p = payload.split(',');
        if (p.size() >= 4) {
            m_cursor = QRectF(p[0].toInt(), p[1].toInt(), p[2].toInt() + 1, p[3].toInt() + 1);
            if (!m_pages[0].contains(m_cursor))
                resizeSheet();
            emit caretChanged();
            emit revealCaret();
        }
        return true;
    }
    case LOK_CALLBACK_CELL_FORMULA:
        m_formula = QString::fromUtf8(payload);
        emit cellChanged();
        return true;
    case LOK_CALLBACK_CELL_ADDRESS:
        m_address = QString::fromUtf8(payload);
        if (m_address == m_requestedAddress) m_requestedAddress.clear();
        if (m_tools.remove("RangeSummary"))
            emit toolsChanged();
        emit cellChanged();
        return true;
    case LOK_CALLBACK_SET_PART:
        refreshTabs();
        polish();
        return true;
    case LOK_CALLBACK_INVALIDATE_HEADER:
    case LOK_CALLBACK_INVALIDATE_SHEET_GEOMETRY:
        polish();
        return true;
    case LOK_CALLBACK_DOCUMENT_SIZE_CHANGED:
        resizeSheet();
        return true;
    case LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR:
    case LOK_CALLBACK_CURSOR_VISIBLE:
        return true;
    default:
        return false;
    }
}
