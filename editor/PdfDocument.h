#pragma once

#include <QImage>
#include <QVariantList>
#include <memory>

namespace Poppler { class Document; }

class PdfDocument
{
public:
    explicit PdfDocument(const QString &input);
    ~PdfDocument();
    QList<QRectF> pages() const;
    QImage render(int index, QRectF area, QSize size) const;
    bool save(const QString &path) const;
    bool canAnnotate() const;
    QVariantList annotations(int index) const;
    bool add(int index, const QRectF &normalized, const QString &text, bool highlight);
    bool remove(int index, int position);
    QRectF search(int &index, const QString &text, bool backward, bool matchCase, bool words);
    QString text(int index, const QRectF &area) const;
    QString replace(int index, const QString &from, const QString &to);

private:
#ifdef Q_OS_MACOS
    struct Native;
    std::unique_ptr<Native> m_doc;
    int m_match = -1;
#else
    std::unique_ptr<Poppler::Document> m_doc;
#endif
    QRectF m_hit;
    QString m_query;
    int m_last = -1;
    int m_lastFlags = -1;
};
