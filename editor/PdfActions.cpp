#include "OfficePage.h"
#include "PdfDocument.h"

#include <QClipboard>
#include <QGuiApplication>

namespace {
QRectF normalized(QRectF area, const QSizeF &size)
{
    return QRectF(area.x() / size.width(), area.y() / size.height(),
                  area.width() / size.width(), area.height() / size.height())
        .normalized().intersected(QRectF(0, 0, 1, 1));
}
}

QVariantList OfficePage::annotations() const
{
    return pdf() ? m_pdf->annotations(m_index) : QVariantList{};
}

bool OfficePage::canAnnotate() const { return pdf() && m_pdf->canAnnotate(); }

int OfficePage::pdfArea(const QRectF &area, QRectF &relative) const
{
    if (!pdf() || area.isEmpty()) return -1;
    const int index = viewPage(area.top());
    const auto frame = paper(index + 1);
    if (!frame.contains(area.topLeft()) || viewPage(area.bottom()) != index)
        return -1;
    relative = normalized(area.translated(-frame.topLeft()), frame.size());
    return relative.isEmpty() ? -1 : index;
}

void OfficePage::annotate(const QRectF &area, const QString &text, bool highlight)
{
    QRectF relative;
    const int index = pdfArea(area, relative);
    if (index < 0) {
        emit problem("Zaznacz obszar w obrębie jednej strony.");
        return;
    }
    if (!m_pdf->add(index, relative, text, highlight)) {
        emit problem("Nie można dodać tej adnotacji.");
        return;
    }
    setPageIndex(index);
    changed();
}

void OfficePage::removeAnnotation(int index)
{
    if (pdf() && m_pdf->remove(m_index, index))
        changed();
}

void OfficePage::copyPdf(const QRectF &area)
{
    if (!pdf())
        return;
    QRectF relative;
    const int index = pdfArea(area, relative);
    if (index < 0) {
        emit problem("Zaznacz obszar w obrębie jednej strony.");
        return;
    }
    setPageIndex(index);
    const auto value = m_pdf->text(index, relative);
    if (value.isEmpty()) {
        emit problem("Brak tekstu do skopiowania w tym obszarze.");
        return;
    }
    QGuiApplication::clipboard()->setText(value);
    emit copied();
}

bool OfficePage::replacePdf(const QString &from, const QString &to)
{
    if (!pdf())
        return false;
    auto error = m_pdf->replace(m_index, from, to);
    if (!error.isEmpty()) {
        emit problem(error);
        return false;
    }
    m_selection.clear();
    m_cursor = {};
    m_pdfMatch = -1;
    emit caretChanged();
    emit selectionChanged();
    changed();
    return true;
}
