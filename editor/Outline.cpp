#include "FileStore.h"

#include <QXmlStreamReader>
#include <archive.h>
#include <archive_entry.h>

namespace {
// Optional navigation must have a small, fixed cost even for huge documents.
// Read only the text part of a package already accepted by the editor.
QByteArray body(const QString &path, const QString &format)
{
    constexpr auto limit = 8 * 1024 * 1024;
    if (format == "fodt") {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly) && file.size() <= limit)
            return file.read(limit);
        return {};
    }
    const QByteArray part = format == "docx" ? "word/document.xml" : "content.xml";
    std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), &archive_read_free);
    archive_read_support_format_zip_seekable(reader.get());
    if (archive_read_open_filename(reader.get(), QFile::encodeName(path), 65536) != ARCHIVE_OK)
        return {};
    archive_entry *entry = nullptr;
    while (archive_read_next_header(reader.get(), &entry) == ARCHIVE_OK) {
        if (part != archive_entry_pathname(entry))
            continue;
        const auto size = archive_entry_size(entry);
        if (size <= 0 || size > limit || archive_entry_is_encrypted(entry))
            return {};
        QByteArray xml(size, Qt::Uninitialized);
        if (archive_read_data(reader.get(), xml.data(), size) == size)
            return xml;
        break;
    }
    return {};
}

const QString odf = QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:text:1.0");
const QString word = QStringLiteral("http://schemas.openxmlformats.org/wordprocessingml/2006/main");

int headingLevel(QXmlStreamReader &xml)
{
    int level = 0;
    while (xml.readNextStartElement()) {
        const auto value = xml.attributes().value(word, u"val");
        if (xml.namespaceUri() == word && xml.name() == u"pStyle"
            && value.startsWith(u"Heading", Qt::CaseInsensitive))
            level = value.sliced(7).toInt();
        if (xml.namespaceUri() == word && xml.name() == u"outlineLvl") {
            bool valid = false;
            const int index = value.toInt(&valid);
            level = valid && index >= 0 && index < 9 ? index + 1 : 0;
        }
        xml.skipCurrentElement();
    }
    return level;
}
}

QVariantList FileStore::headings(const QString &path, const QString &format)
{
    if (format != "fodt" && format != "odt" && format != "docx")
        return {};
    const bool docx = format == "docx";
    const auto &ns = docx ? word : odf;
    const QStringView paragraph = docx ? u"p" : u"h";
    QXmlStreamReader xml(body(path, format));
    QVariantList result;
    while (!xml.atEnd() && result.size() < 500) {
        if (xml.readNext() == QXmlStreamReader::DTD)
            return {};
        if (!xml.isStartElement() || xml.namespaceUri() != ns || xml.name() != paragraph)
            continue;
        int level = docx ? 0 : xml.attributes().value(odf, u"outline-level").toInt();
        QString text;
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isEndElement() && xml.namespaceUri() == ns && xml.name() == paragraph)
                break;
            if (xml.isCharacters() && !docx && text.size() <= 512)
                text += xml.text();
            if (!xml.isStartElement())
                continue;
            if (xml.namespaceUri() != ns)
                xml.skipCurrentElement();
            else if (docx && xml.name() == u"pPr")
                level = headingLevel(xml);
            else if (docx && xml.name() == u"t" && level && text.size() <= 512)
                text += xml.readElementText();
            else if (!docx && xml.name() == u"s" && text.size() <= 512)
                text += QString(qBound(1, xml.attributes().value(odf, u"c").toInt(), 512), ' ');
            else if (!docx && xml.name() == u"tab" && text.size() <= 512)
                text += '\t';
        }
        if (level >= 1 && level <= 10 && text.size() <= 512 && !text.trimmed().isEmpty())
            result.append(QVariantMap{{"title", text}, {"level", level}});
    }
    return xml.hasError() ? QVariantList{} : result;
}
