#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.hxx>

#include <QElapsedTimer>
#include <QFileInfo>
#include <QImage>
#include <QTemporaryDir>
#include <QUrl>

#include <iostream>
#include <memory>
#include <sys/resource.h>

static QByteArray fileUrl(const QString& path)
{
    return QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toEncoded();
}

static int fail(lok::Office& office, const char* step)
{
    char* error = office.getError();
    std::cerr << step << ": " << (error ? error : "") << '\n';
    if (error)
        office.freeError(error);
    return 1;
}

// Top of the fixture at 96 dpi. LOK uses 1440 twips per inch.
static QImage renderTop(lok::Document& doc)
{
    const auto format = doc.getTileMode() == LOK_TILEMODE_RGBA
        ? QImage::Format_RGBA8888 : QImage::Format_ARGB32;
    QImage tile(768, 256, format);
    tile.fill(Qt::white);
    doc.paintTile(tile.bits(), tile.width(), tile.height(), 0, 0,
                  tile.width() * 15, tile.height() * 15);
    return tile;
}

// One process per operation. The test driver supplies only local, synthetic files.
int main(int argc, char** argv)
{
    if (argc != 4 && argc != 5) {
        std::cerr << "Usage: roundtrip LO_PROGRAM INPUT OUTPUT [INSERT_UTF8]\n";
        return 2;
    }
    const QString input = QString::fromUtf8(argv[2]);
    const QString output = QString::fromUtf8(argv[3]);
    if (!QFileInfo(input).isFile()) {
        std::cerr << "Missing input\n";
        return 2;
    }
    if (QFileInfo::exists(output) || QFileInfo(output).isSymLink()) {
        std::cerr << "Refusing to overwrite: output already exists\n";
        return 2;
    }

    QTemporaryDir profile;
    if (!profile.isValid()) {
        std::cerr << "Cannot create a temporary profile\n";
        return 1;
    }
    QElapsedTimer timer;
    timer.start();
    std::unique_ptr<lok::Office> office(lok::lok_cpp_init(argv[1], fileUrl(profile.path())));
    if (!office) {
        std::cerr << "LibreOfficeKit initialization failed\n";
        return 1;
    }
    std::unique_ptr<lok::Document> doc(office->documentLoad(fileUrl(input)));
    if (!doc)
        return fail(*office, "documentLoad");
    const auto suffix = QFileInfo(input).suffix().toLower();
    const bool sheet = suffix == "fods" || suffix == "ods" || suffix == "xlsx";
    if (doc->getDocumentType() != (sheet ? LOK_DOCTYPE_SPREADSHEET : LOK_DOCTYPE_TEXT)) {
        std::cerr << "Unexpected document type for " << argv[2] << '\n';
        return 1;
    }
    if (argc == 5) {
        doc->initializeForRendering();
        const QImage before = renderTop(*doc);
        const QByteArray text(argv[4]);
        if (!doc->paste("text/plain;charset=utf-8", text.constData(), text.size()))
            return fail(*office, "paste");
        if (renderTop(*doc) == before) {
            std::cerr << "No visible change after paste\n";
            return 1;
        }
    }
    if (!doc->saveAs(fileUrl(output)))
        return fail(*office, "saveAs");
    if (argc == 5) {
        rusage usage{};
#ifdef __APPLE__
        constexpr long rssUnitsPerMiB = 1024 * 1024; // Darwin reports bytes.
#else
        constexpr long rssUnitsPerMiB = 1024; // Linux reports KiB.
#endif
        if (getrusage(RUSAGE_SELF, &usage) == 0)
            std::cout << "LOK init → saveAs: " << timer.elapsed() << " ms, peak RSS: "
                      << usage.ru_maxrss / rssUnitsPerMiB << " MiB\n";
    }
    return 0;
}
