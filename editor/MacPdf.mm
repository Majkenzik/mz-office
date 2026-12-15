#import <PDFKit/PDFKit.h>

#include "PdfDocument.h"

#include <QRegularExpression>

namespace {
constexpr qreal twips = 20;
constexpr auto crop = kCGPDFCropBox;

// Use the same crop and rotation for rendering, search and hit testing.
// Quartz and PDFKit use bottom-left coordinates. Qt uses top-left coordinates.
struct Geometry {
    QSizeF size;
    CGAffineTransform matrix;
    explicit Geometry(CGPDFPageRef page)
    {
        const auto box = CGPDFPageGetBoxRect(page, crop);
        size = QSizeF(box.size.width, box.size.height);
        if (CGPDFPageGetRotationAngle(page) % 180) size.transpose();
        matrix = CGPDFPageGetDrawingTransform(page, crop,
            CGRectMake(0, 0, size.width(), size.height()), 0, true);
    }
    CGRect flip(CGRect r) const
    {
        r.origin.y = size.height() - CGRectGetMaxY(r);
        return r;
    }
};
}

struct PdfDocument::Native {
    PDFDocument *document = nil;
};

PdfDocument::PdfDocument(const QString &input) : m_doc(std::make_unique<Native>())
{
    NSURL *url = [NSURL fileURLWithPath:input.toNSString()];
    m_doc->document = [[PDFDocument alloc] initWithURL:url];
}

PdfDocument::~PdfDocument() = default;

QList<QRectF> PdfDocument::pages() const
{
    auto doc = m_doc->document;
    if (!doc || doc.isLocked) return {};
    QList<QRectF> result;
    for (NSUInteger index = 0; index < doc.pageCount; ++index) {
        auto ref = [doc pageAtIndex:index].pageRef;
        if (!ref) return {};
        const auto size = Geometry(ref).size;
        if (size.isEmpty() || size.width() > 14400 || size.height() > 14400) return {};
        result.append(QRectF(QPointF(), size * twips));
    }
    return result;
}

QImage PdfDocument::render(int index, QRectF area, QSize size) const
{
    PDFPage *page = [m_doc->document pageAtIndex:index];
    if (!page.pageRef || area.isEmpty() || size.isEmpty()) return {};
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) return {};
    image.fill(Qt::white);
    auto rgb = CGColorSpaceCreateDeviceRGB();
    auto ctx = CGBitmapContextCreate(image.bits(), size.width(), size.height(), 8,
        image.bytesPerLine(), rgb, kCGBitmapByteOrder32Host | kCGImageAlphaPremultipliedFirst);
    CGColorSpaceRelease(rgb);
    if (!ctx) return {};
    const Geometry geo(page.pageRef);
    CGContextScaleCTM(ctx, size.width() * twips / area.width(), size.height() * twips / area.height());
    CGContextTranslateCTM(ctx, -area.left() / twips, area.bottom() / twips - geo.size.height());
    CGContextConcatCTM(ctx, geo.matrix);
    CGContextDrawPDFPage(ctx, page.pageRef);
    CGContextRelease(ctx);
    return image;
}

QRectF PdfDocument::search(int &index, const QString &query, bool backward, bool matchCase, bool words)
{
    if (query.isEmpty()) return {};
    auto escaped = QRegularExpression::escape(query);
    if (words) escaped = "\\b" + escaped + "\\b";
    QRegularExpression pattern(escaped, QRegularExpression::UseUnicodePropertiesOption);
    if (!matchCase)
        pattern.setPatternOptions(pattern.patternOptions() | QRegularExpression::CaseInsensitiveOption);
    const int count = int(m_doc->document.pageCount);
    const int step = backward ? -1 : 1;
    const int flags = int(words) + 2 * int(matchCase);
    for (int offset = 0; offset <= count && count; ++offset) {
        const int i = (index + step * offset + count) % count;
        PDFPage *page = [m_doc->document pageAtIndex:i];
        const auto content = QString::fromNSString(page.string);
        const bool repeat = !offset && m_last == i && m_query == query && m_lastFlags == flags;
        auto matches = pattern.globalMatch(content);
        QRegularExpressionMatch match;
        while (matches.hasNext()) {
            auto next = matches.next();
            if (repeat && (next.capturedStart() - m_match) * step <= 0) continue;
            match = next;
            if (!backward) break;
        }
        if (!match.hasMatch()) continue;
        PDFSelection *selection = [page selectionForRange:
            NSMakeRange(match.capturedStart(), match.capturedLength())];
        const Geometry geo(page.pageRef);
        auto bounds = geo.flip(CGRectApplyAffineTransform([selection boundsForPage:page], geo.matrix));
        if (CGRectIsEmpty(bounds)) continue;
        m_query = query;
        m_match = match.capturedStart();
        m_lastFlags = flags;
        m_last = index = i;
        return QRectF(bounds.origin.x * twips, bounds.origin.y * twips,
                      bounds.size.width * twips, bounds.size.height * twips);
    }
    return {};
}

QString PdfDocument::text(int index, const QRectF &area) const
{
    if (!m_doc->document.allowsCopying || area.isEmpty()) return {};
    PDFPage *page = [m_doc->document pageAtIndex:index];
    const Geometry geo(page.pageRef);
    auto rect = geo.flip(CGRectMake(area.x() * geo.size.width(), area.y() * geo.size.height(),
                                    area.width() * geo.size.width(), area.height() * geo.size.height()));
    auto selected = [page selectionForRect:CGRectApplyAffineTransform(rect, CGAffineTransformInvert(geo.matrix))];
    return QString::fromNSString(selected.string);
}

// The Mac reader never rewrites a PDF. Writer and Calc can still export one.
bool PdfDocument::canAnnotate() const { return false; }
QVariantList PdfDocument::annotations(int) const { return {}; }
bool PdfDocument::save(const QString &) const { return false; }
bool PdfDocument::add(int, const QRectF &, const QString &, bool) { return false; }
bool PdfDocument::remove(int, int) { return false; }
QString PdfDocument::replace(int, const QString &, const QString &)
{
    return "PDF na macOS jest dostępny tylko do odczytu.";
}
