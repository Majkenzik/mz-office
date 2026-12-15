// Compiled into the CI-only .app so the checks run with its real entitlements.
#include "OfficePage.h"
#include "FileStore.h"
#include "Publication.h"
#include "PdfDocument.h"
#include "PlatformPaths.h"

#include <QCryptographicHash>
#include <QFileOpenEvent>
#include <QQuickWindow>
#include <QScreen>
#include <QtTest>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
bool denied(int error) { return error == EACCES || error == EPERM; }

bool blockedOutsideRead(const QString &path)
{
    const int fd = ::open(QFile::encodeName(path), O_RDONLY);
    if (fd < 0) return denied(errno);
    ::close(fd);
    return false;
}

bool blockedConnection()
{
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return denied(errno);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(9);
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const int status = ::connect(fd, reinterpret_cast<sockaddr *>(&local), sizeof(local));
    const auto error = errno;
    ::close(fd);
    // A closed port (ECONNREFUSED) is not evidence of network isolation.
    return status < 0 && denied(error);
}
}

#define CHECK(...) do { if (!(__VA_ARGS__)) { \
    qCritical() << "FAIL mac.cpp" << __LINE__ << #__VA_ARGS__; return 1; \
} } while (false)
#define EVENTUALLY(...) CHECK(QTest::qWaitFor([&] { return (__VA_ARGS__); }, 8000))

namespace {
int layoutTest(QQuickWindow *window, OfficePage *page)
{
    const auto screen = window->screen()->availableGeometry();
    const auto wide = QSize(1160, 850).boundedTo(screen.size() - QSize(40, 80))
        .expandedTo(QSize(980, 480));
    qInfo() << "Desktop" << screen << "initial window" << window->frameGeometry();
    for (const auto size : {QSize(720, 480), wide}) {
        // Cocoa can adjust the height for the title bar and Dock. Check the
        // actual content, layout breakpoint and position on the desktop.
        window->resize(size);
        EVENTUALLY(window->property("wide").toBool() == (size.width() >= 980));
        const auto image = window->grabWindow();
        qInfo() << "Requested" << size << "client" << window->geometry()
                << "frame" << window->frameGeometry() << "pixels" << image.size();
        CHECK(!image.isNull() && screen.contains(window->frameGeometry().center()));
        CHECK(window->contentItem()->width() >= 720 && window->contentItem()->height() >= 480);
    }
    qInfo() << "PASS Cocoa window and Qt Quick rendering at two sizes";
    auto *side = window->findChild<QQuickItem *>("studioSidebar");
    qInfo() << "Opening Studio example";
    CHECK(side && page->open(":plan"));
    qInfo() << "Example opened. Waiting for sidebar and caret";
    EVENTUALLY(side->isVisible() && page->caret().height() > 0);
    CHECK(page->headings().size() == 3);
    const auto top = page->caret().top();
    qInfo() << "Navigating to heading";
    CHECK(page->goToHeading(1));
    EVENTUALLY(page->caret().top() > top + 100);
    CHECK(!page->modified());
    QTest::keyClick(window, Qt::Key_F8);
    EVENTUALLY(window->property("focusMode").toBool() && !side->isVisible());
    QTest::keyClick(window, Qt::Key_F8);
    EVENTUALLY(side->isVisible());
    window->resize(720, 480);
    EVENTUALLY(!side->isVisible());
    window->resize(wide);
    EVENTUALLY(side->isVisible());
    qInfo() << "PASS Studio sidebar, outline, focus mode and compact layout";

    return 0;
}

int commandsTest(QQuickWindow *window, OfficePage *page, const QString &base)
{
    auto *query = window->findChild<QQuickItem *>("slashQuery");
    CHECK(query);
    const auto type = [window](const QString &text) {
        for (const auto ch : text) {
            QKeyEvent event(QEvent::KeyPress, ch.toUpper().unicode(), Qt::NoModifier, ch);
            QCoreApplication::sendEvent(window, &event);
        }
    };
    CHECK(page->open(":blank"));
    EVENTUALLY(page->hasActiveFocus() && page->caret().height() > 0);
    type("/");
    EVENTUALLY(query->hasActiveFocus());
    type("nagl");
    QTest::keyClick(window, Qt::Key_Return);
    EVENTUALLY(page->hasActiveFocus() && page->modified());
    type("Plan tygodnia");
    QTest::keyClick(window, Qt::Key_Return);
    type("/");
    EVENTUALLY(query->hasActiveFocus());
    type("tab 4x3");
    QTest::keyClick(window, Qt::Key_Return);
    EVENTUALLY(page->tools().value("InTable").toBool());
    type("Wtorek");
    const auto report = base + " Studio";
    CHECK(page->saveCopy(report, "docx"));
    CHECK(page->open(report + ".docx"));
    CHECK(page->headings().size() == 1);
    CHECK(page->headings().first().toMap().value("title") == "Plan tygodnia");
    page->findText("Wtorek", false);
    EVENTUALLY(page->selectedText() == "Wtorek");
    qInfo() << "PASS Studio slash commands, heading and table content after DOCX reopen";

    return 0;
}

int writerTest(QQuickWindow *window, OfficePage *page, const QString &base)
{
    const QString dir = PlatformPaths::documents();
    const QString phrase = "Zażółć gęślą jaźń – Kraków";
    for (const QString &format : QStringList{"odt", "docx"}) {
        CHECK(page->open(":blank"));
        EVENTUALLY(page->caret().height() > 0);
        page->insert(phrase);
        EVENTUALLY(page->modified());
        CHECK(page->saveCopy(base, format));
        const auto name = base + "." + format;
        const auto original = FileStore::digest(dir + name);
        CHECK(!original.isEmpty());
        CHECK(!page->saveCopy(base, format));
        CHECK(FileStore::digest(dir + name) == original);
        CHECK(page->open(name));
        EVENTUALLY(page->caret().height() > 0);
        page->command("SelectAll");
        EVENTUALLY(page->selectedText().contains(phrase));
        CHECK(!window->grabWindow().isNull());
        qInfo() << "PASS Writer edit, no-clobber, reopen and Unicode" << format;
    }

    return 0;
}

int pdfTest(OfficePage *page, const QString &base)
{
    const QString dir = PlatformPaths::documents();
    CHECK(page->open(base + ".docx"));
    EVENTUALLY(page->caret().height() > 0);
    CHECK(page->saveCopy(base, "pdf"));
    const QString pdf = base + ".pdf";
    CHECK(page->open(pdf));
    CHECK(page->pdf() && !page->canAnnotate());
    page->findText("Kraków", false);
    EVENTUALLY(!page->selection().isEmpty());
    PdfDocument reader(dir + pdf);
    const auto bounds = reader.pages();
    CHECK(bounds.size() == 1);
    CHECK(reader.text(0, QRectF(0, 0, 1, 1)).contains("Kraków"));
    auto image = reader.render(0, bounds.first(), QSize(595, 842));
    CHECK(!image.isNull());
    int darkPixels = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (qGray(image.pixel(x, y)) < 200) ++darkPixels;
    CHECK(darkPixels > 20);
    qInfo() << "PASS PDF export, PDFKit search, text extraction and rasterization";

    return 0;
}

int calcTest(QQuickWindow *window, OfficePage *page, const QString &base)
{
    for (const QString &format : QStringList{"ods", "xlsx"}) {
        CHECK(page->open(":cells"));
        EVENTUALLY(page->formula() == "2");
        CHECK(page->setCell("7", 0));
        CHECK(page->saveCopy(base, format));
        CHECK(page->open(base + "." + format));
        CHECK(page->goTo("A3"));
        EVENTUALLY(page->formula() == "=SUM(A1:A2)");
        EVENTUALLY(page->selectedText().trimmed() == "10");
        CHECK(!window->grabWindow().isNull());
        qInfo() << "PASS Calc recalculated formula and reopen" << format;
    }

    return 0;
}

int filesTest(QQuickWindow *window, OfficePage *page, QObject *panel, const QString &base)
{
    const QString dir = PlatformPaths::documents();
    const auto pdf = base + ".pdf";
    CHECK(page->open(":home"));
    const auto source = dir + base + ".docx";
    const auto original = FileStore::digest(source);
    CHECK(!original.isEmpty());
    CHECK(PublicationTest::preservesConcurrentFile(source));
    qInfo() << "PASS concurrent creation during export";
    QFileOpenEvent first(source);
    QCoreApplication::sendEvent(qApp, &first);
    EVENTUALLY(!page->sheet() && page->format() == "docx" && !page->canSave());
    EVENTUALLY(page->caret().height() > 0);
    page->insert("Kopia ");
    EVENTUALLY(page->modified());
    const auto drafts = page->drafts();
    CHECK(page->checkpoint());
    CHECK(page->drafts().size() == drafts.size() + 1);
    QFileOpenEvent second(dir + pdf);
    QCoreApplication::sendEvent(qApp, &second);
    EVENTUALLY(panel->property("visible").toBool() && panel->property("pending") == ":import");
    QTest::keyClick(window, Qt::Key_Escape);
    EVENTUALLY(window->property("free").toBool());
    CHECK(page->modified() && !page->pdf());

    QEvent quit(QEvent::Quit);
    QCoreApplication::sendEvent(qApp, &quit);
    EVENTUALLY(panel->property("visible").toBool() && panel->property("pending") == ":close");
    CHECK(!quit.isAccepted() && page->modified() && window->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);
    EVENTUALLY(window->property("free").toBool());
    QTemporaryDir other;
    CHECK(other.isValid());
    const auto copy = other.filePath("Drugi plik.DOCX");
    CHECK(page->saveSelectedCopy(copy, "docx"));
    CHECK(page->drafts() == drafts);
    const auto copied = FileStore::digest(copy);
    CHECK(!copied.isEmpty() && page->canSave());
    CHECK(!page->saveSelectedCopy(copy, "docx"));
    page->insert("Aktualizacja ");
    EVENTUALLY(page->modified());
    CHECK(page->save());
    CHECK(!page->modified() && FileStore::digest(copy) != copied);
    const auto backupDir = dir + ".mz-backup/" +
        QCryptographicHash::hash(other.path().toUtf8(), QCryptographicHash::Sha256).toHex() + "/";
    CHECK(FileStore::digest(backupDir + QFileInfo(copy).fileName()) == copied);
    CHECK(FileStore::digest(source) == original);
    qInfo() << "PASS simulated Finder and Quit events, draft, copy and previous version";
    return 0;
}
}

int macSmokeTest(QQuickWindow *window)
{
    const auto args = QCoreApplication::arguments();
    CHECK(args.size() == 3 && args.at(1) == "--self-test");
    CHECK(blockedOutsideRead(args.last()));
    CHECK(blockedConnection());
    qInfo() << "PASS App Sandbox denied unrelated file and TCP connection";

    CHECK(QGuiApplication::platformName() == "cocoa");
    CHECK(window->property("mac").toBool());
    CHECK(!(window->flags() & Qt::FramelessWindowHint));
    CHECK(QTest::qWaitForWindowExposed(window, 12000));
    auto *page = window->findChild<OfficePage *>("writer");
    auto *panel = window->findChild<QObject *>("filePanel");
    CHECK(page && panel);
    QObject::connect(page, &OfficePage::problem, page, [](const QString &message) {
        qInfo() << "Editor:" << message;
    });
    window->requestActivate();
    const QString base = "Próba " + QUuid::createUuid().toString(QUuid::Id128).left(8);
    int failures = layoutTest(window, page);
    failures += commandsTest(window, page, base);
    failures += writerTest(window, page, base);
    failures += pdfTest(page, base);
    failures += calcTest(window, page, base);
    failures += filesTest(window, page, panel, base);
    if (!failures) {
        CHECK(!page->modified());
        CHECK(window->close());
        CHECK(!window->isVisible());
    }
    qInfo() << "Studio test groups failed:" << failures;
    return failures ? 1 : 0;
}
