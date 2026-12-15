// Run PDFium in a short-lived process. LibreOffice may have initialized its own
// instance in the editor. Only the public C functions below are needed here.
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibrary>

namespace {
struct Output {
    int version = 1;
    int (*writeBlock)(Output *, const void *, unsigned long) =
        [](Output *self, const void *bytes, unsigned long n) -> int {
            return self->file.write(static_cast<const char *>(bytes), n) == qint64(n);
        };
    QFile file;
};
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 4)
        return 2;
    const bool rewrite = QByteArray(argv[3]) == "--rewrite";
    QFile input;
    if (!input.open(stdin, QIODevice::ReadOnly))
        return 2;
    const auto request = QJsonDocument::fromJson(input.readAll()).object();
    const QString from = request["from"].toString(), to = request["to"].toString();
    if (!rewrite && (from.isEmpty() || to.isEmpty() || from == to))
        return 2;

    using Handle = void *;
    using Wide = unsigned short;
    QLibrary lib("/runtime/libreoffice/program/libpdfiumlo.so");
    if (!lib.load())
        return 3;
#define API(symbol, result, ...) \
    const auto symbol = reinterpret_cast<result (*)(__VA_ARGS__)>(lib.resolve(#symbol)); \
    if (!symbol) return 3
    API(FPDF_InitLibrary, void);
    API(FPDF_LoadDocument, Handle, const char *, const char *);
    API(FPDF_LoadPage, Handle, Handle, int);
    API(FPDFText_LoadPage, Handle, Handle);
    API(FPDFPage_CountObjects, int, Handle);
    API(FPDFPage_GetObject, Handle, Handle, int);
    API(FPDFPageObj_GetType, int, Handle);
    API(FPDFTextObj_GetText, unsigned long, Handle, Handle, Wide *, unsigned long);
    API(FPDFText_SetText, int, Handle, const Wide *);
    API(FPDFPage_GenerateContent, int, Handle);
    API(FPDF_SaveAsCopy, int, Handle, Output *, unsigned long);
    API(FPDFText_ClosePage, void, Handle);
    API(FPDF_ClosePage, void, Handle);
    API(FPDF_CloseDocument, void, Handle);
    API(FPDF_DestroyLibrary, void);
#undef API

    FPDF_InitLibrary();
    auto doc = FPDF_LoadDocument(argv[1], nullptr);
    if (!doc)
        return 4;
    if (!rewrite) {
        auto page = FPDF_LoadPage(doc, QByteArray(argv[3]).toInt());
        auto text = page ? FPDFText_LoadPage(page) : nullptr;
        if (!text)
            return 4;
        QString original;
        Handle hit = nullptr;
        const int count = FPDFPage_CountObjects(page);
        for (int i = 0; i < count; ++i) {
            const auto obj = FPDFPage_GetObject(page, i);
            if (!obj || FPDFPageObj_GetType(obj) != 1)
                continue;
            const auto n = FPDFTextObj_GetText(obj, text, nullptr, 0);
            if (n < 4 || n % 2 || n > 1048576)
                continue;
            QString value(n / 2, QChar::Null);
            if (FPDFTextObj_GetText(obj, text, reinterpret_cast<Wide *>(value.data()), n) != n)
                continue;
            value.chop(1);
            if (value.contains(from)) {
                if (hit || value.count(from) != 1)
                    return 5;
                hit = obj;
                original = value;
            }
        }
        FPDFText_ClosePage(text);
        if (!hit)
            return 5;
        const auto replacement = original.replace(from, to);
        if (!FPDFText_SetText(hit, replacement.utf16()) || !FPDFPage_GenerateContent(page))
            return 6;
        FPDF_ClosePage(page);
    }
    Output output;
    output.file.setFileName(QString::fromLocal8Bit(argv[2]));
    if (!output.file.open(QFile::WriteOnly | QFile::NewOnly)
        || !FPDF_SaveAsCopy(doc, &output, 2) || !output.file.flush())
        return 7;
    FPDF_CloseDocument(doc);
    FPDF_DestroyLibrary();
    return 0;
}
