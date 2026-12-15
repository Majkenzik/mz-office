#include "OfficePage.h"

#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtTest>
#include <algorithm>
#include <cstdio>

namespace {
struct Memory {
    qint64 rss = 0, pss = 0;
};

void addMemory(Memory &total, qint64 pid)
{
    QFile info(QString("/proc/%1/smaps_rollup").arg(pid));
    if (!info.open(QFile::ReadOnly))
        qFatal("Cannot read smaps_rollup");
    for (const auto &line : info.readAll().split('\n')) {
        if (line.startsWith("Rss:"))
            total.rss += line.simplified().split(' ').at(1).toLongLong();
        if (line.startsWith("Pss:"))
            total.pss += line.simplified().split(' ').at(1).toLongLong();
    }
}

void sample(const char *label, const QList<qint64> &others = {})
{
    Memory total;
    addMemory(total, QCoreApplication::applicationPid());
    for (auto pid : others)
        addMemory(total, pid);
    qInfo("%s RSS %.1f MiB, PSS %.1f MiB", label, total.rss / 1024., total.pss / 1024.);
}

// Look just to the right of the original caret. A dark glyph, rather than
// the caret position alone, is evidence that Writer has painted this key.
bool hasInk(QQuickWindow *window, const QRectF &caret)
{
    const auto frame = window->grabWindow();
    const double scale = double(frame.width()) / window->width();
    for (int y = qRound(caret.top() * scale); y < qRound(caret.bottom() * scale); ++y)
        for (int x = qRound((caret.left() + 3) * scale); x < qRound((caret.left() + 9) * scale); ++x)
            if (frame.valid(x, y) && frame.pixelColor(x, y).lightness() < 130)
                return true;
    return false;
}
}

int runEditor(int argc, char **argv)
{
    QElapsedTimer startup;
    startup.start();
    QGuiApplication app(argc, argv);
    QQuickStyle::setStyle("Basic");
    qmlRegisterType<OfficePage>("MzOffice", 1, 0, "OfficePage");
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"initialFile", ":plan"}});
    engine.load(QUrl("qrc:/editor/Main.qml"));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (!window || !QTest::qWaitForWindowExposed(window))
        return 1;
    auto *page = window->findChild<OfficePage *>("writer");
    if (!page || !page->ready() || !QTest::qWaitFor([&] { return page->caret().height() > 0; }))
        return 1;
    if (app.arguments().contains("--hold")) {
        QTest::qWait(100);
        std::puts("ready");
        std::fflush(stdout);
        std::getchar();
        return 0;
    }

    qInfo("Example ready in %lld ms", startup.elapsed());
    QTest::qWait(100);
    sample("One editor");
    QProcess other[2];
    for (auto &child : other) {
        child.start("/app", {"--hold"});
        if (!child.waitForReadyRead(5000) || child.readLine() != "ready\n")
            return 1;
    }
    sample("Three editors (total)", {other[0].processId(), other[1].processId()});
    for (auto &child : other) {
        child.closeWriteChannel();
        if (!child.waitForFinished(5000) || child.exitStatus() != QProcess::NormalExit
            || child.exitCode() != 0)
            return 1;
    }

    if (!page->open(":blank") || !QTest::qWaitFor([&] { return page->caret().height() > 0; }))
        return 1;
    QTest::qWait(100);
    int renders = 0;
    qint64 pixels = 0;
    QObject::connect(page, &OfficePage::rasterized, &app, [&](qint64 area) {
        ++renders;
        pixels += area;
    });
    QList<double> delays;
    for (int i = 0; i < 15; ++i) {
        const auto caret = page->mapRectToScene(page->caret());
        if (hasInk(window, caret))
            qFatal("Expected an empty region before typing");
        QElapsedTimer timer;
        timer.start();
        QTest::keyClick(window, Qt::Key_W);
        do {
            QTest::qWait(2);
            if (timer.elapsed() > 2000)
                qFatal("No new glyph after keypress");
        } while (!hasInk(window, caret));
        delays.append(timer.nsecsElapsed() / 1e6);
        QTest::qWait(40);
    }
    const auto first = delays.front();
    std::sort(delays.begin(), delays.end());
    qInfo("15 keys: first %.1f ms, median %.1f ms, max %.1f ms, %d renders, %.2f MP",
          first, delays[7], delays.last(), renders, pixels / 1e6);
    renders = 0;
    for (int i = 0; i < 12; ++i) {
        QTest::keyClick(window, Qt::Key_Left);
        QTest::qWait(45);
    }
    qInfo("12 arrow keys: %d renders", renders);
    page->setZoom(2.0);
    QTest::qWait(150);
    sample("Zoom 200%");
    page->setZoom(1.0);
    for (int i = 1; i <= 100; ++i) {
        // First isolate repeated opens, then alternate the image size as well.
        // Sample only at 100% zoom so all RSS readings cover the same area.
        if (i > 10)
            page->setZoom(i % 2 ? 2.0 : 1.0);
        renders = 0;
        if (!page->open(":plan"))
            return 1;
        QTest::qWait(100);
        if (!QTest::qWaitFor([&] { return renders > 0 && page->caret().height() > 0; }, 2000))
            qFatal("Document %d did not finish drawing", i);
        if (i == 1 || i == 5 || i == 10 || i == 50 || i == 100)
            sample(qPrintable(QString("Reopen %1").arg(i)));
    }
    return 0;
}
