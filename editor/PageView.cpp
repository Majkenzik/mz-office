#include "OfficePage.h"
#include "PdfDocument.h"

#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.hxx>

#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGRectangleNode>
#include <QVarLengthArray>
#include <algorithm>
#include <cmath>

namespace {
constexpr qreal twipsPerPixel = 1440.0 / 96.0;
constexpr qreal gap = 20;
constexpr qreal overscan = 72;

// Pages are ordered vertically. This lookup runs on every scroll, including
// for documents with thousands of pages.
int pageAt(const QList<QRectF> &rects, qreal y)
{
    auto it = std::lower_bound(rects.cbegin(), rects.cend(), y,
        [](const QRectF &rect, qreal position) { return rect.bottom() < position; });
    if (it == rects.cend()) return rects.size() - 1;
    if (it != rects.cbegin() && y - (it - 1)->bottom() < it->top() - y)
        --it;
    return int(it - rects.cbegin());
}
}

int OfficePage::viewPage(qreal y) const
{
    return sheet() ? 0 : pageAt(m_frames, y);
}

int OfficePage::cursorPage() const
{
    if (sheet()) return 0;
    if (pdf()) return m_pdfMatch;
    if (m_cursor.height() <= 0) return -1;
    const auto index = pageAt(m_pages, m_cursor.center().y());
    if (index < 0 || !m_pages[index].contains(m_cursor.center())) return -1;
    return index;
}

void OfficePage::setPageIndex(int index)
{
    if (index < 0 || index >= pageCount() || index == m_index)
        return;
    m_index = index;
    emit pageNumberChanged();
    if (pdf()) emit annotationsChanged();
}

QRectF OfficePage::paper(int number) const
{
    if (sheet() && number == 1) return boundingRect();
    return m_frames.value(number - 1);
}

bool OfficePage::onPaper(const QPointF &point) const
{
    return paper(viewPage(point.y()) + 1).contains(point);
}

qreal OfficePage::paperWidth() const
{
    return m_paperWidth;
}

bool OfficePage::goToPage(int number)
{
    if (!ready() || sheet() || number < 1 || number > pageCount())
        return false;
    forceActiveFocus();
    const int index = number - 1;
    if (m_doc) {
        if (!finishInput()) return false;
        m_doc->setPart(index);
        m_slashBoundary = true;
    }
    const auto frame = paper(number);
    emit scrollTo(frame.center().x() - m_viewport.width() / 2, frame.top() - 24);
    setPageIndex(index);
    return true;
}

void OfficePage::turnPage(int step)
{
    if (step == -1 || step == 1)
        goToPage(pageNumber() + step);
}

void OfficePage::setZoom(qreal value)
{
    value = qBound(0.5, value, 2.0);
    if (qFuzzyCompare(value, m_zoom))
        return;
    // Keep the same point of the same sheet of paper in view. The gap
    // between pages has constant screen size, even at fractional zoom.
    const auto center = m_viewport.center();
    const auto index = viewPage(center.y());
    const auto frame = paper(index + 1);
    const auto relative = (center - frame.topLeft()) / m_zoom;
    const bool atTop = m_viewport.top() <= 0;
    const bool keepCaret = m_doc && !sheet() && m_selection.isEmpty()
        && !caret().isEmpty() && m_viewport.intersects(caret());
    m_zoom = value;
    updatePage();
    emit zoomChanged();
    if (!sheet() && !frame.isEmpty() && !m_viewport.isEmpty()) {
        const auto anchor = paper(index + 1).topLeft() + relative * value;
        emit scrollTo(anchor.x() - m_viewport.width() / 2,
                      atTop ? -24 : anchor.y() - m_viewport.height() / 2);
        // A narrower workspace can shift the beginning of the line behind
        // the sidebar. Preserve an on-screen insertion point across zooms.
        if (keepCaret)
            emit revealCaret();
    }
}

void OfficePage::updatePage()
{
    if (!ready()) return;
    const qreal factor = m_zoom / twipsPerPixel;
    qreal widest = 0;
    for (const auto &p : std::as_const(m_pages))
        widest = qMax(widest, p.width());
    m_paperWidth = widest / twipsPerPixel;
    m_frames.clear();
    m_frames.reserve(pageCount());
    qreal y = 0;
    for (const auto &p : std::as_const(m_pages)) {
        const auto x = (widest - p.width()) * factor / 2;
        m_frames.append(QRectF(QPointF(x, y), p.size() * factor));
        y += p.height() * factor + gap;
    }
    setImplicitSize(widest * factor, y - gap);
    if (m_doc)
        m_doc->setClientZoom(qRound(1000 * m_zoom), qRound(1000 * m_zoom), 15000, 15000);
    polish();
    emit selectionChanged();
    emit caretChanged();
    if (sheet()) emit revealCaret();
}

void OfficePage::itemChange(ItemChange change, const ItemChangeData &data)
{
    QQuickItem::itemChange(change, data);
    if (change == ItemDevicePixelRatioHasChanged && ready())
        polish();
}

void OfficePage::setViewport(const QRectF &rect)
{
    if (m_viewport == rect) return;
    const bool resizing = m_viewport.size() != rect.size();
    m_viewport = rect;
    if (ready()) {
        if (!sheet() && !rect.isEmpty())
            setPageIndex(viewPage(rect.center().y()));
        if (sheet() || resizing || !m_renderArea.contains(rect.intersected(boundingRect())))
            polish();
    }
    emit viewportChanged();
}

QRectF OfficePage::local(const QRectF &rect, int index) const
{
    const auto factor = m_zoom / twipsPerPixel;
    const auto offset = rect.topLeft() - m_pages[index].topLeft();
    return QRectF(paper(index + 1).topLeft() + offset * factor, rect.size() * factor);
}

QRectF OfficePage::caret() const
{
    if (!ready() || m_cursor.height() <= 0)
        return {};
    const int index = cursorPage();
    if (index < 0) return {};
    auto result = local(m_cursor, index);
    if (!sheet() && !pdf()) result.setWidth(1.5);
    return result;
}

QList<QRectF> OfficePage::selection() const
{
    return mappedSelection(0, pageCount() - 1);
}

QList<QRectF> OfficePage::visibleHighlights() const
{
    if (m_selection.isEmpty() || m_renderArea.isEmpty()) return {};
    return mappedSelection(viewPage(m_renderArea.top()), viewPage(m_renderArea.bottom()));
}

QList<QRectF> OfficePage::mappedSelection(int from, int to) const
{
    QList<QRectF> result;
    if (!ready() || from < 0 || to < from) return result;
    for (const auto &rect : m_selection) {
        const int first = pdf() ? m_pdfMatch : pageAt(m_pages, rect.top());
        if (first < 0 || first > to) continue;
        const int last = pdf() ? first : pageAt(m_pages, rect.bottom());
        for (int i = qMax(from, first); i <= qMin(last, to); ++i) {
            const auto part = rect.intersected(m_pages[i]);
            if (!part.isEmpty()) result.append(local(part, i));
        }
    }
    return result;
}

// Keep only tiles intersecting the viewport and a small scroll margin.
// All engine calls happen on the GUI thread before scene graph synchronisation.
void OfficePage::updatePolish()
{
    if (!ready() || !window()) return;
    if (sheet()) updateHeaders();
    const auto area = m_viewport.adjusted(-overscan, -overscan, overscan, overscan).intersected(boundingRect());
    if (area.isEmpty()) return;
    const qreal factor = twipsPerPixel / m_zoom;
    const int first = viewPage(area.top());
    const int last = viewPage(area.bottom());
    if (first < 0) return;
    const bool pageRangeChanged = m_renderArea.isEmpty() || first != viewPage(m_renderArea.top())
        || last != viewPage(m_renderArea.bottom());
    m_renderArea = area;
    if (pageRangeChanged && !m_selection.isEmpty()) emit visibleHighlightsChanged();
    m_tiles.resize(last - first + 1);
    QRect visible;
    QVarLengthArray<QRect, 4> regions(m_tiles.size());
    for (int index = first; index <= last; ++index) {
        const auto &p = m_pages.at(index);
        auto &tile = m_tiles[index - first];
        tile.paper = paper(index + 1);
        tile.target = {};
        const auto part = area.intersected(tile.paper);
        if (part.isEmpty()) continue;
        const auto origin = p.topLeft() + (part.topLeft() - tile.paper.topLeft()) * factor;
        auto &region = regions[index - first];
        region = QRectF(origin, part.size() * factor).toAlignedRect().intersected(p.toRect());
        visible = visible.united(region);
    }
    if (m_doc && !visible.isEmpty())
        m_doc->setClientVisibleArea(visible.x(), visible.y(), visible.width(), visible.height());
    for (int index = first; index <= last; ++index) {
        const auto &region = regions.at(index - first);
        if (region.isEmpty()) continue;
        auto &tile = m_tiles[index - first];
        const auto target = local(region, index);
        const auto physical = target.size() * window()->effectiveDevicePixelRatio();
        const auto pixels = physical.toSize().boundedTo(QSize(4096, 4096));
        if (pixels.isEmpty()) continue;
        auto &image = tile.pixels;
        if (pdf()) {
            image = m_pdf->render(index, region, pixels);
            if (image.isNull()) {
                emit problem("Nie udało się wyświetlić strony PDF.");
                continue;
            }
        } else {
            const auto format = m_doc->getTileMode() == LOK_TILEMODE_RGBA
                ? QImage::Format_RGBA8888 : QImage::Format_ARGB32;
            if (image.size() != pixels || image.format() != format || !image.isDetached())
                image = QImage(pixels, format);
            if (image.isNull()) continue;
            image.fill(Qt::white);
            m_doc->paintTile(image.bits(), pixels.width(), pixels.height(),
                             region.x(), region.y(), region.width(), region.height());
        }
        tile.target = target;
        emit rasterized(qint64(pixels.width()) * pixels.height());
    }
    m_newPixels = true;
    update();
}

QSGNode *OfficePage::updatePaintNode(QSGNode *node, UpdatePaintNodeData *)
{
    if (node && !m_newPixels && !m_tiles.isEmpty()) return node;
    delete node;
    if (m_tiles.isEmpty()) return nullptr;
    auto *root = new QSGNode;
    auto rect = [this, root](const QRectF &bounds, QColor color) {
        auto *r = window()->createRectangleNode();
        r->setColor(color);
        r->setRect(bounds);
        root->appendChildNode(r);
    };
    for (const auto &tile : std::as_const(m_tiles)) {
        if (!sheet()) {
            rect(tile.paper.adjusted(-2, 0, 2, 4), QColor(16, 24, 40, 9));
            rect(tile.paper.adjusted(-1, -1, 1, 1), QColor("#e4e6ea"));
        }
        rect(tile.paper, Qt::white);
        if (tile.target.isEmpty()) continue;
        auto *image = window()->createImageNode();
        image->setOwnsTexture(true);
        image->setTexture(window()->createTextureFromImage(tile.pixels, QQuickWindow::TextureIsOpaque));
        image->setRect(tile.target);
        root->appendChildNode(image);
    }
    m_newPixels = false;
    return root;
}
