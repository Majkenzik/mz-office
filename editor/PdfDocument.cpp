#include "PdfDocument.h"
#include "OfficePage.h"

#include <QClipboard>
#include <algorithm>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <poppler-qt6.h>
#include <poppler-annotation.h>
#include <poppler-form.h>

namespace {
constexpr double twips = 20.0;
const QSet<Poppler::Annotation::SubType> markTypes{Poppler::Annotation::AText, Poppler::Annotation::AHighlight};

QRectF normalized(QRectF area, const QSizeF &size)
{
    return QRectF(area.x() / size.width(), area.y() / size.height(),
                  area.width() / size.width(), area.height() / size.height())
        .normalized().intersected(QRectF(0, 0, 1, 1));
}

void configure(Poppler::Document &doc)
{
    doc.setRenderHint(Poppler::Document::Antialiasing);
    doc.setRenderHint(Poppler::Document::TextAntialiasing);
}

bool editable(const Poppler::Document &doc)
{
    return !doc.isLocked() && !doc.isEncrypted() && doc.signatures().empty();
}
}

PdfDocument::PdfDocument(const QString &input) : m_doc(Poppler::Document::load(input))
{
    if (m_doc && !m_doc->isLocked())
        configure(*m_doc);
}

PdfDocument::~PdfDocument() = default;

QList<QRectF> PdfDocument::pages() const
{
    QList<QRectF> result;
    if (!m_doc || m_doc->isLocked())
        return result;
    const int count = m_doc->numPages();
    for (int i = 0; i < count; ++i) {
        auto page = m_doc->page(i);
        if (!page || page->pageSizeF().isEmpty() || page->pageSizeF().width() > 14400
            || page->pageSizeF().height() > 14400)
            return {};
        result.append(QRectF(QPointF(), page->pageSizeF() * twips));
    }
    return result;
}

QImage PdfDocument::render(int index, QRectF area, QSize size) const
{
    auto page = m_doc->page(index);
    const auto x = size.width() / area.width(), y = size.height() / area.height();
    return page->renderToImage(1440 * x, 1440 * y, qRound(area.left() * x),
                               qRound(area.top() * y), size.width(), size.height());
}

bool PdfDocument::save(const QString &path) const
{
    if (!editable(*m_doc))
        return false;
    QTemporaryDir tmp;
    if (!tmp.isValid())
        return false;
    const auto intermediate = tmp.filePath("annotations.pdf");
    auto writer = m_doc->pdfConverter();
    writer->setPDFOptions(Poppler::PDFConverter::WithChanges);
    writer->setOutputFileName(intermediate);
    if (!writer->convert())
        return false;
    writer.reset();

    // Poppler may leave an oversized cross-reference table in incremental
    // updates. Rebuild the table before the copy reaches the user.
    QProcess worker;
    worker.start("/pdf-edit", {intermediate, path, "--rewrite"});
    worker.closeWriteChannel();
    if (!worker.waitForFinished(12000) || worker.exitStatus() != QProcess::NormalExit
        || worker.exitCode() != 0)
        return false;
    auto check = Poppler::Document::load(path);
    return check && !check->isLocked() && check->numPages() == m_doc->numPages();
}

bool PdfDocument::canAnnotate() const
{
    return m_doc && editable(*m_doc) && m_doc->okToAddNotes();
}

QVariantList PdfDocument::annotations(int index) const
{
    QVariantList list;
    const auto page = m_doc->page(index);
    for (const auto &mark : page->annotations(markTypes)) {
        const auto flags = mark->flags();
        list.append(QVariantMap{
            {"text", mark->contents()},
            {"highlight", mark->subType() == Poppler::Annotation::AHighlight},
            {"area", mark->boundary()},
            {"locked", flags.testFlag(Poppler::Annotation::DenyDelete)
                    || flags.testFlag(Poppler::Annotation::DenyWrite)}
        });
    }
    return list;
}

bool PdfDocument::add(int index, const QRectF &rect, const QString &text, bool highlight)
{
    if (!canAnnotate() || rect.isEmpty() || (!highlight && text.trimmed().isEmpty()))
        return false;
    auto page = m_doc->page(index);
    std::unique_ptr<Poppler::Annotation> mark;
    if (highlight) {
        using Highlight = Poppler::HighlightAnnotation;
        auto ann = std::make_unique<Highlight>();
        Highlight::Quad quad{};
        quad.points[0] = rect.topLeft();
        quad.points[1] = rect.topRight();
        quad.points[2] = rect.bottomRight();
        quad.points[3] = rect.bottomLeft();
        quad.capStart = quad.capEnd = true;
        quad.feather = 0.1;
        ann->setHighlightType(Highlight::Highlight);
        ann->setHighlightQuads({quad});
        mark = std::move(ann);
    } else {
        auto ann = std::make_unique<Poppler::TextAnnotation>(Poppler::TextAnnotation::Linked);
        ann->setTextIcon("Comment");
        mark = std::move(ann);
    }
    mark->setBoundary(rect);
    mark->setAuthor("MZ Office");
    mark->setContents(text.trimmed());
    mark->setCreationDate(QDateTime::currentDateTime());
    auto style = mark->style();
    style.setColor(highlight ? QColor("#ffdf51") : QColor("#42b78d"));
    mark->setStyle(style);
    page->addAnnotation(mark.get());
    return true;
}

bool PdfDocument::remove(int index, int position)
{
    if (!canAnnotate())
        return false;
    auto page = m_doc->page(index);
    auto marks = page->annotations(markTypes);
    if (position < 0 || size_t(position) >= marks.size())
        return false;
    auto &mark = marks.at(position);
    if (mark->flags() & (Poppler::Annotation::DenyDelete | Poppler::Annotation::DenyWrite))
        return false;
    // Poppler takes ownership on removal.
    page->removeAnnotation(mark.release());
    return true;
}

QRectF PdfDocument::search(int &index, const QString &query, bool backward, bool matchCase, bool words)
{
    Poppler::Page::SearchFlags flags;
    if (!matchCase) flags |= Poppler::Page::IgnoreCase;
    if (words) flags |= Poppler::Page::WholeWords;
    const int count = m_doc->numPages();
    const int step = backward ? -1 : 1;
    for (int offset = 0; offset <= count; ++offset) {
        const int i = (index + step * offset + count) % count;
        auto page = m_doc->page(i);
        auto hits = page->search(query, flags);
        if (hits.isEmpty())
            continue;
        int pos = backward ? hits.size() - 1 : 0;
        if (offset == 0 && query == m_query && m_lastFlags == int(flags) && i == m_last && hits.contains(m_hit))
            pos = hits.indexOf(m_hit) + step;
        if (pos < 0 || pos >= hits.size())
            continue;
        m_last = index = i;
        m_lastFlags = int(flags);
        m_hit = hits.at(pos);
        m_query = query;
        return QRectF(m_hit.topLeft() * twips, m_hit.size() * twips);
    }
    return {};
}

QString PdfDocument::text(int index, const QRectF &area) const
{
    if (!m_doc->okToCopy() || area.isEmpty())
        return {};
    auto page = m_doc->page(index);
    const auto size = page->pageSizeF();
    return page->text(QRectF(area.x() * size.width(), area.y() * size.height(),
                             area.width() * size.width(), area.height() * size.height()));
}

QString PdfDocument::replace(int index, const QString &from, const QString &to)
{
    if (!editable(*m_doc) || !m_doc->okToChange() || !m_doc->okToCopy())
        return "Dokument jest chroniony lub podpisany.";
    if (from.isEmpty() || to.isEmpty() || from == to || from.contains('\n') || to.contains('\n'))
        return "Podaj dwa różne fragmenty tekstu w jednym wierszu.";
    auto original = m_doc->page(index);
    const auto oldText = original->text({});
    if (oldText.count(from) != 1)
        return "Wybierz tekst występujący dokładnie raz na tej stronie. Wielkość liter ma znaczenie.";
    QTemporaryDir tmp;
    const auto input = tmp.filePath("input.pdf"), output = tmp.filePath("result.pdf");
    if (!tmp.isValid() || !save(input))
        return "Nie udało się przygotować kopii PDF.";
    QProcess worker;
    worker.start("/pdf-edit", {input, output, QString::number(index)});
    if (!worker.waitForStarted(2000))
        return "Proces edycji PDF jest niedostępny.";
    worker.write(QJsonDocument(QJsonObject{{"from", from}, {"to", to}}).toJson());
    worker.closeWriteChannel();
    const QString refused = "Nie można zachować układu lub znaków. Spróbuj krótszego tekstu lub dodaj komentarz.";
    if (!worker.waitForFinished(12000)) {
        worker.kill();
        worker.waitForFinished();
        return "Przekroczono czas edycji PDF.";
    }
    if (worker.exitStatus() != QProcess::NormalExit || worker.exitCode() != 0)
        return refused;
    QFile result(output);
    if (!result.open(QIODevice::ReadOnly))
        return refused;
    auto checked = Poppler::Document::loadFromData(result.readAll());
    if (!checked || checked->numPages() != m_doc->numPages())
        return refused;
    configure(*checked);
    auto revised = checked->page(index);
    if (!revised || qAbs(revised->pageSizeF().width() - original->pageSizeF().width()) > 0.01
        || qAbs(revised->pageSizeF().height() - original->pageSizeF().height()) > 0.01
        || revised->text({}) != QString(oldText).replace(from, to)
        || revised->annotations().size() != original->annotations().size())
        return refused;

    // Reject layout drift outside the edited text. A visually covered word
    // would already have failed the independent text extraction above.
    const auto before = original->search(from), after = revised->search(to);
    if (before.size() != 1 || after.isEmpty())
        return refused;
    const auto hit = before.first();
    auto nearest = std::min_element(after.begin(), after.end(), [&](QRectF a, QRectF b) {
        return (a.topLeft() - hit.topLeft()).manhattanLength()
            < (b.topLeft() - hit.topLeft()).manhattanLength();
    });
    if ((nearest->topLeft() - hit.topLeft()).manhattanLength() > 3
        || nearest->right() > revised->pageSizeF().width())
        return refused;
    auto words = original->textList(), updated = revised->textList();
    const auto zone = hit.united(*nearest).adjusted(-0.2, -0.2, 0.2, 0.2);
    for (const auto &word : words) {
        if (hit.intersects(word->boundingBox()))
            continue;
        if (zone.intersects(word->boundingBox()))
            return refused;
    }
    // Preserve positions of all words outside the replacement, in reading order.
    size_t pos = 0;
    for (const auto &word : words) {
        if (hit.intersects(word->boundingBox()))
            continue;
        while (pos < updated.size() && nearest->intersects(updated[pos]->boundingBox()))
            ++pos;
        if (pos >= updated.size() || updated[pos]->text() != word->text()
            || (updated[pos]->boundingBox().topLeft() - word->boundingBox().topLeft()).manhattanLength() > 1)
            return refused;
        ++pos;
    }
    original.reset();
    revised.reset();
    m_doc = std::move(checked);
    m_last = -1;
    return {};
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
