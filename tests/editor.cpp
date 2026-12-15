#include "OfficePage.h"
#include "FileStore.h"
#include "Publication.h"

#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtTest>
#include <QXmlStreamReader>
#include <QPdfWriter>
#include <QPainter>
#include <archive.h>
#include <archive_entry.h>

class EditorTest : public QObject
{
    Q_OBJECT
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    OfficePage *page = nullptr;

    QQuickItem *byName(QQuickItem *parent, const QString &name)
    {
        if (parent->objectName() == name && parent->isVisible())
            return parent;
        for (auto *child : parent->childItems())
            if (auto *match = byName(child, name))
                return match;
        return nullptr;
    }

    void click(const QString &name)
    {
        auto *item = byName(window->contentItem(), name);
        QVERIFY2(item && item->isVisible() && item->isEnabled(), qPrintable(name));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          item->mapToScene(item->boundingRect().center()).toPoint());
    }

    QQuickItem *fileEntry(QQuickItem *parent, const QString &name)
    {
        if (parent->property("text").toString() == name)
            return parent;
        for (auto *child : parent->childItems())
            if (auto *match = fileEntry(child, name))
                return match;
        return nullptr;
    }

    void type(const QString &text)
    {
        for (QChar c : text) {
            QKeyEvent event(QEvent::KeyPress, c.toUpper().unicode(), Qt::NoModifier, c);
            QCoreApplication::sendEvent(window, &event);
        }
    }

    QByteArray bytes(const QString &fileName)
    {
        QFile file("/documents/" + fileName);
        if (!file.open(QFile::ReadOnly))
            return {};
        return file.readAll();
    }

    void verifyCommands(const QString &format, int rows, int columns, const QString &base = "Raport")
    {
        const bool odt = format == "odt";
        const QByteArray part = odt ? "content.xml" : "word/document.xml";
        const auto path = QFile::encodeName("/documents/" + base + "." + format);
        std::unique_ptr<archive, decltype(&archive_read_free)> package(archive_read_new(), &archive_read_free);
        archive_read_support_format_zip(package.get());
        QCOMPARE(archive_read_open_filename(package.get(), path.constData(), 65536), ARCHIVE_OK);
        archive_entry *entry = nullptr;
        while (archive_read_next_header(package.get(), &entry) == ARCHIVE_OK) {
            if (part != archive_entry_pathname(entry))
                continue;
            QByteArray contents(archive_entry_size(entry), Qt::Uninitialized);
            QCOMPARE(archive_read_data(package.get(), contents.data(), contents.size()), contents.size());
            QXmlStreamReader xml(contents);
            int rowCount = 0, cellCount = 0;
            bool heading = false;
            while (!xml.atEnd()) {
                if (xml.readNext() != QXmlStreamReader::StartElement)
                    continue;
                const auto tag = xml.qualifiedName();
                if (tag == (odt ? u"table:table-row" : u"w:tr")) ++rowCount;
                if (tag == (odt ? u"table:table-cell" : u"w:tc")) ++cellCount;
                if (odt && tag == u"text:h" && xml.attributes().value("text:outline-level") == u"1")
                    heading = true;
                if (!odt && tag == u"w:pStyle" && xml.attributes().value("w:val") == u"Heading1")
                    heading = true;
            }
            QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
            QVERIFY(heading);
            QCOMPARE(rowCount, rows);
            QCOMPARE(cellCount, rows * columns);
            return;
        }
        QFAIL("Missing document XML");
    }

    bool visibleSelection()
    {
        if (page->selection().isEmpty())
            return false;
        const auto frame = window->grabWindow();
        const qreal scale = qreal(frame.width()) / window->width();
        const auto rect = page->mapRectToScene(page->selection().first());
        const auto area = QRectF(rect.topLeft() * scale, rect.size() * scale)
                              .toAlignedRect().intersected(frame.rect());
        int highlight = 0;
        int ink = 0;
        for (int y = area.top(); y <= area.bottom(); ++y) {
            for (int x = area.left(); x <= area.right(); ++x) {
                const auto color = frame.pixelColor(x, y);
                if (color.blue() > color.red() + 12 && color.blue() > color.green() + 20)
                    ++highlight;
                if (color.lightness() < 100)
                    ++ink;
            }
        }
        return ink > 5 && highlight > area.width() * area.height() / 2;
    }

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle("Basic");
        qmlRegisterType<OfficePage>("MzOffice", 1, 0, "OfficePage");
        engine.setInitialProperties({{"initialFile", ":plan"}});
        engine.load(QUrl("qrc:/editor/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        page = window->findChild<OfficePage *>("writer");
        QVERIFY(page);
        QTRY_VERIFY(page->ready());
        QTRY_VERIFY(page->hasActiveFocus());
        QTRY_VERIFY(page->caret().height() > 0);
        QCOMPARE(page->pageCount(), 1);
        qInfo() << "Device pixel ratio" << window->devicePixelRatio();
        if (qEnvironmentVariableIsSet("QT_SCALE_FACTOR"))
            QCOMPARE(window->devicePixelRatio(), qEnvironmentVariable("QT_SCALE_FACTOR").toDouble());
        QVERIFY(!window->grabWindow().isNull());
    }

    void windowFrame()
    {
        QVERIFY(window->flags().testFlag(Qt::FramelessWindowHint));
        auto *root = window->contentItem();
        auto *outline = byName(root, "windowOutline");
        auto *space = byName(root, "titleSpace");
        auto *maximize = byName(root, "maximizeWindow");
        QVERIFY(outline && space && maximize);
        QCOMPARE(outline->size(), QSizeF(window->size()));
        const auto initial = window->size();
        const auto titlePoint = space->mapToScene(space->boundingRect().center()).toPoint();
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, titlePoint);
        QTRY_COMPARE(window->visibility(), QWindow::Maximized);
        QTRY_VERIFY(!outline->isVisible());
        QCOMPARE(maximize->property("hint").toString(), "Przywróć rozmiar");
        QVERIFY(!window->grabWindow().isNull());
        click("maximizeWindow");
        QTRY_COMPARE(window->visibility(), QWindow::Windowed);
        QTRY_VERIFY(outline->isVisible());
        QTRY_COMPARE(window->size(), initial);

        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        type("Pierwsza wersja");
        QVERIFY(page->saveCopy("Szczegółowy harmonogram pracy na najbliższe spotkanie zespołu", "docx"));
        type(" robocza");
        QTRY_VERIFY(page->modified());
        auto *title = byName(root, "documentTitle");
        auto *save = byName(root, "save");
        auto *minimize = byName(root, "minimizeWindow");
        auto *close = byName(root, "closeWindow");
        QVERIFY(title && save && minimize && close);
        for (int width : {720, 810, 820, 841, 880, 900, 923, 979, 980, 1040, 1132, 1160}) {
            window->resize(width, 600);
            QTRY_COMPARE(outline->width(), qreal(width));
            QVERIFY(!window->grabWindow().isNull());
            auto *insert = byName(root, "commands");
            auto *undo = byName(root, "Undo");
            auto *view = byName(root, "documentView");
            QVERIFY(insert && undo && view);
            QVERIFY2(insert->mapToScene({insert->width(), 0}).x() <= width, qPrintable(QString::number(width)));
            QVERIFY(undo->mapToScene({0, 0}).x() >= view->mapToScene({0, 0}).x());
            QVERIFY(title->width() >= 48);
            QVERIFY(space->width() >= 50);
            QVERIFY(save->mapToScene({save->width(), 0}).x() < minimize->mapToScene({0, 0}).x());
            QVERIFY(close->mapToScene({close->width(), 0}).x() <= width);
            if (width == 720 && qEnvironmentVariableIsSet("MZ_GALLERY"))
                QVERIFY(window->grabWindow().save("/documents/compact.png"));
        }
        window->resize(initial);
        QTRY_COMPARE(outline->size(), QSizeF(initial));
        for (int v : {0, 1, 2}) {
            for (int h : {0, 1, 2}) {
                if (v == 1 && h == 1) continue;
                const int edges = (v == 0 ? Qt::TopEdge : v == 2 ? Qt::BottomEdge : 0)
                                | (h == 0 ? Qt::LeftEdge : h == 2 ? Qt::RightEdge : 0);
                auto *handle = byName(outline, "resizeEdge" + QString::number(edges));
                QVERIFY(handle);
                const QPointF hit(2 + h * (initial.width() - 4) / 2, 2 + v * (initial.height() - 4) / 2);
                QVERIFY(handle->contains(handle->mapFromScene(hit)));
            }
        }
        click("closeWindow");
        auto *panel = window->findChild<QObject *>("filePanel");
        QVERIFY(panel);
        QTRY_VERIFY(panel->property("visible").toBool());
        QCOMPARE(panel->property("mode").toString(), "discard");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        QVERIFY(window->isVisible() && page->modified());
        click("home");
        QTRY_VERIFY(panel->property("visible").toBool());
        QCOMPARE(panel->property("pending").toString(), ":home");
        QVERIFY(!window->grabWindow().isNull());
        click("discardChanges");
        QTRY_VERIFY(!panel->property("visible").toBool());
        QTRY_VERIFY(!page->ready());
        QVERIFY(byName(root, "closeWindow"));
        QVERIFY(page->open(":plan"));
    }

    void outlineLimits()
    {
        QTemporaryFile file;
        QVERIFY(file.open());
        const QByteArray start = R"(<body xmlns:t="urn:oasis:names:tc:opendocument:xmlns:text:1.0">)";
        const QByteArray heading = R"(<t:h t:outline-level="2">Zażółć<t:s t:c="2"/><t:span>gęślą</t:span></t:h>)";
        auto read = [&](const QByteArray &contents) {
            if (!file.resize(0) || !file.seek(0) || file.write(contents) != contents.size() || !file.flush())
                return QVariantList{};
            return FileStore::headings(file.fileName(), "fodt");
        };
        auto headings = read(start + "<t:p>Treść</t:p>" + heading.repeated(510) + "</body>");
        QCOMPARE(headings.size(), 500);
        QCOMPARE(headings.first().toMap()["title"].toString(), "Zażółć  gęślą");
        QCOMPARE(headings.first().toMap()["level"].toInt(), 2);
        QVERIFY(read(start + heading).isEmpty());
        QVERIFY(read("<!DOCTYPE body>" + start + heading + "</body>").isEmpty());
        QVERIFY(read(start + heading + QByteArray(8 * 1024 * 1024, ' ') + "</body>").isEmpty());
    }

    void studio()
    {
        auto *root = window->contentItem();
        auto *panel = window->findChild<QObject *>("filePanel");
        auto *help = window->findChild<QObject *>("shortcutHelp");
        auto *view = byName(root, "documentView");
        QVERIFY(panel && help && view);
        QVERIFY(page->open(":plan"));
        QCOMPARE(page->headings().size(), 3);
        QVERIFY(!page->goToHeading(3));
        QVERIFY(!page->goToHeading(-1));
        QTRY_VERIFY(page->caret().height() > 0);
        const auto top = page->caret().top();
        QTRY_VERIFY(byName(root, "outlineEntry2"));
        QVERIFY(!window->grabWindow().isNull());
        click("outlineEntry2");
        QTRY_VERIFY(page->caret().top() > top + 150);
        const auto middle = page->caret().top();
        click("outlineEntry3");
        QTRY_VERIFY(page->caret().top() > middle + 80);
        QVERIFY(!page->modified());
        click("outlineToggle");
        QTRY_VERIFY(!byName(root, "outlineEntry2"));
        click("outlineToggle");
        QTRY_VERIFY(byName(root, "outlineEntry2"));

        click("sidebarSearch");
        QTRY_VERIFY(byName(root, "findQuery") && byName(root, "findQuery")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        click("keyboardHelp");
        QTRY_VERIFY(help->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        const auto full = window->size();
        click("toggleSidebar");
        QTRY_COMPARE(view->width(), qreal(full.width()));
        QTest::keyClick(window, Qt::Key_Backslash, Qt::ControlModifier);
        QTRY_COMPARE(view->width(), qreal(full.width() - 232));
        click("focusMode");
        QTRY_VERIFY(!byName(root, "studioSidebar") && !byName(root, "formatBar"));
        QTRY_COMPARE(view->width(), qreal(full.width()));
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(byName(root, "findQuery") && byName(root, "findQuery")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F8);
        QTRY_VERIFY(byName(root, "studioSidebar") && byName(root, "formatBar"));
        window->resize(720, 480);
        QTRY_VERIFY(!byName(root, "studioSidebar"));
        QVERIFY(!window->grabWindow().isNull());
        click("toggleSidebar");
        QTRY_VERIFY(byName(root, "studioSidebar"));
        QTRY_COMPARE(view->width(), 720.);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!byName(root, "studioSidebar"));
        window->resize(full);
        QTRY_VERIFY(byName(root, "studioSidebar"));
        QVERIFY(!page->modified());

        QVERIFY(page->saveCopy("Sekcje", "odt"));
        QVERIFY(page->open("Sekcje.odt"));
        QCOMPARE(page->headings().size(), 3);
        QVERIFY(page->saveCopy("Sekcje", "docx"));
        QVERIFY(page->open("Sekcje.docx"));
        QCOMPARE(page->headings().size(), 3);
        QTRY_VERIFY(page->caret().height() > 0);
        QVERIFY(page->goToHeading(1));
        QTRY_VERIFY(qAbs(page->caret().top() - middle) < 70);
        QVERIFY(!page->modified());
        type("Nowy ");
        QVERIFY(page->checkpoint());
        QCOMPARE(page->headings().at(1).toMap()["title"].toString(), "Nowy Harmonogram");
        QTRY_VERIFY(byName(root, "recentFile0"));
        QVERIFY(!window->grabWindow().isNull());
        click("recentFile0");
        QTRY_VERIFY(panel->property("visible").toBool());
        QCOMPARE(panel->property("mode").toString(), "discard");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        QCOMPARE(page->fileName(), "Sekcje.docx");
        QVERIFY(page->modified());
        click("recentFile0");
        QTRY_VERIFY(panel->property("visible").toBool());
        const auto pending = panel->property("pending").toString();
        QVERIFY(!pending.isEmpty() && pending != page->fileName());
        QVERIFY(!window->grabWindow().isNull());
        click("discardChanges");
        QTRY_COMPARE(page->fileName(), pending);
        QVERIFY(!page->modified());

        QVERIFY(page->open(":cells"));
        QVERIFY(page->headings().isEmpty());
        QTRY_VERIFY(byName(root, "outlineEntry1"));
        QVERIFY(!window->grabWindow().isNull());
        click("outlineEntry1");
        QTRY_COMPARE(page->currentSheet(), 1);
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        QVERIFY(!window->grabWindow().isNull());
        click("alignment");
        QTRY_VERIFY(byName(root, "CenterPara"));
        QVERIFY(!window->grabWindow().isNull());
        click("CenterPara");
        QTRY_VERIFY(page->tools().value("CenterPara").toBool());
        QVERIFY(page->open(":plan"));
    }

    void roundtrip_data()
    {
        QTest::addColumn<QString>("format");
        QTest::newRow("odt") << QString("odt");
        QTest::newRow("docx") << QString("docx");
    }

    void roundtrip()
    {
        QFETCH(QString, format);
        const auto source = "Źródło testowe." + format;
        const auto copy = "Kopia." + format;
        QVERIFY(page->open(":plan"));
        QTRY_VERIFY(page->caret().height() > 0);
        click("new");
        QTRY_COMPARE(page->title(), "Bez tytułu");
        QTRY_VERIFY(page->caret().height() > 0);
        const auto margin = page->caret().left();
        QInputMethodEvent commit;
        commit.setCommitString("Trasa: , Gdańsk");
        QCoreApplication::sendEvent(window, &commit);
        QTRY_VERIFY(page->caret().left() > margin + 50);
        QVERIFY(page->saveCopy("Źródło testowe", format));
        const auto original = bytes(source);
        QVERIFY(original.startsWith("PK"));
        QVERIFY(page->open(source));
        QTRY_VERIFY(page->caret().height() > 0);

        // Measure the insertion point in Writer, move away, then hit it with the mouse.
        for (int i = 0; i < 7; ++i) {
            const auto previous = page->caret().left();
            QTest::keyClick(window, Qt::Key_Right);
            QTRY_VERIFY(page->caret().left() > previous);
        }
        const auto target = page->caret().center();
        QTest::keyClick(window, Qt::Key_End);
        QTRY_VERIFY(page->caret().left() > target.x() + 30);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, page->mapToScene(target).toPoint());
        QTRY_COMPARE(page->caret().center(), target);
        type("Łódź");
        QTRY_VERIFY(page->caret().left() > target.x() + 25);
        QVERIFY(page->modified());
        for (int i = 0; i < 4; ++i)
            QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
        QTRY_COMPARE(page->selectedText(), QString("Łódź"));
        QTRY_COMPARE(page->selection().size(), 1);
        QTRY_VERIFY(qAbs(page->selection().value(0).left() - target.x()) < 2);
        QTRY_VERIFY(visibleSelection());

        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY(page->selection().isEmpty());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), QString("Trasa: , Gdańsk"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_COMPARE(page->selectedText(), QString("Łódź"));
        click("Bold");
        QTRY_VERIFY(page->tools()["Bold"].toBool());

        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
        auto *panel = window->findChild<QObject *>("filePanel");
        QVERIFY(panel);
        QTRY_VERIFY(panel->property("visible").toBool());
        auto *name = window->findChild<QQuickItem *>("fileName");
        QVERIFY(name);
        name->setProperty("text", "Źródło testowe");
        click("confirm");
        QTRY_VERIFY(!panel->property("error").toString().isEmpty());
        QVERIFY(page->modified());
        QCOMPARE(bytes(source), original);
        name->setProperty("text", "Kopia");
        click("confirm");
        QTRY_VERIFY(!panel->property("visible").toBool());
        QVERIFY(!page->modified());
        QVERIFY(bytes(copy).startsWith("PK"));
        QCOMPARE(bytes(source), original);
        click("open");
        auto *list = window->findChild<QQuickItem *>("files");
        QVERIFY(list);
        QTRY_VERIFY(fileEntry(list, copy));
        // Complete the deferred layout of the new delegates before clicking one.
        QVERIFY(!window->grabWindow().isNull());
        QTRY_VERIFY(list->height() >= fileEntry(list, copy)->height() && list->height() > 0);
        auto *entry = fileEntry(list, copy);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          entry->mapToScene(entry->boundingRect().center()).toPoint());
        QTRY_VERIFY(!panel->property("visible").toBool());
        QCOMPARE(page->title(), "Kopia");
        QCOMPARE(page->format(), format);
        QTRY_VERIFY(page->caret().height() > 0);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), QString("Trasa: Łódź, Gdańsk"));
        QTRY_VERIFY(visibleSelection());
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                           page->mapToScene(target + QPointF(12, 0)).toPoint());
        QTRY_COMPARE(page->selectedText(), QString("Łódź"));
        QTRY_VERIFY(page->tools()["Bold"].toBool());
    }

    void selectionAndUnsavedChanges()
    {
        click("new");
        QTRY_VERIFY(page->caret().height() > 0);
        page->setZoom(1.5);
        QTRY_VERIFY(page->viewport().contains(page->caret().center()));
        const auto start = page->caret().center();
        type("Pierwszy tekst");
        QTRY_VERIFY(page->caret().left() > start.x() + 120);
        QTRY_VERIFY(page->tools()["Undo"].toBool());
        const auto end = page->caret().center();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, page->mapToScene(start).toPoint());
        QTest::mouseMove(window, page->mapToScene(end).toPoint());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, page->mapToScene(end).toPoint());
        QTRY_COMPARE(page->selectedText(), QString("Pierwszy tekst"));
        QTRY_VERIFY(visibleSelection());
        auto *panel = window->findChild<QObject *>("filePanel");
        QVERIFY(panel);
        QVERIFY(!window->close());
        QTRY_COMPARE(panel->property("mode").toString(), "discard");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!panel->property("visible").toBool());
        QVERIFY(page->modified());
        QCOMPARE(page->selectedText(), QString("Pierwszy tekst"));
        click("new");
        QTRY_VERIFY(panel->property("visible").toBool());
        click("discardChanges");
        QTRY_VERIFY(!panel->property("visible").toBool());
        QVERIFY(!page->modified());
        QVERIFY(page->selectedText().isEmpty());
        page->setZoom(1.0);
    }

    void saveBeforeSwitch()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        type("Notatka");
        QVERIFY(page->saveCopy("Notatka", "odt"));
        const auto first = bytes("Notatka.odt");
        type(" na jutro");
        QTRY_COMPARE(page->tools().value("WordCount").toString(), "3");
        QTRY_COMPARE(page->tools().value("CharCount").toString(), "16");
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_VERIFY(page->tools().value("CountSelection").toBool());
        click("new");
        auto *panel = window->findChild<QObject *>("filePanel");
        QVERIFY(panel);
        QTRY_COMPARE(panel->property("mode").toString(), "discard");
        QVERIFY(!window->grabWindow().isNull());
        click("confirm");
        QTRY_VERIFY(!panel->property("visible").toBool());
        QVERIFY(!page->modified());
        QVERIFY(!page->canSave());
        QCOMPARE(bytes(".mz-backup/Notatka.odt"), first);
        QVERIFY(page->open("Notatka.odt"));
        QTRY_VERIFY(page->caret().height() > 0);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), "Notatka na jutro");
    }

    void cursorAndViewport()
    {
        QVERIFY(page->open(":plan"));
        QTRY_VERIFY(page->caret().height() > 0);
        QVERIFY(!window->grabWindow().isNull());
        QSignalSpy renders(page, &OfficePage::rasterized);
        for (int i = 0; i < 6; ++i) {
            const auto x = page->caret().x();
            QTest::keyClick(window, Qt::Key_Right);
            QTRY_VERIFY(page->caret().x() > x);
        }
        QTest::qWait(50);
        QCOMPARE(renders.count(), 0);

        auto *view = byName(window->contentItem(), "documentView");
        QVERIFY(view);
        click("fitWidth");
        QTRY_VERIFY(qAbs(page->width() - view->width() + 48) < 1);
        const auto initialSize = window->size();
        window->resize(780, 650);
        QTRY_VERIFY(qAbs(page->width() - view->width() + 48) < 1);
        QTest::keyClick(window, Qt::Key_0, Qt::ControlModifier);
        QTRY_COMPARE(page->zoom(), 1.0);
        window->resize(initialSize);
        QTRY_COMPARE(window->size(), initialSize);
        renders.clear();
        page->setZoom(2.0);
        QVERIFY(!window->grabWindow().isNull());
        QVERIFY(!renders.isEmpty());
        const auto area = page->width() * page->height() * qPow(window->devicePixelRatio(), 2);
        QVERIFY(renders.last().at(0).toLongLong() < area / 2);
        page->setZoom(1.0);
        QVERIFY(!page->modified());
    }

    void searchAndNavigation()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        QInputMethodEvent commit;
        commit.setCommitString("Stacja Łódź na początku.\n" + QString("Wiersz próbny\n").repeated(75)
                               + "Ostatnia stacja ŁÓDŹ.");
        QCoreApplication::sendEvent(window, &commit);
        QTRY_VERIFY(page->pageCount() >= 2);
        QVERIFY(page->saveCopy("Dłuższy dokument", "odt"));
        QVERIFY(page->open("Dłuższy dokument.odt"));
        QTRY_VERIFY(page->caret().height() > 0);
        QCOMPARE(page->pageNumber(), 1);
        auto *bar = window->findChild<QQuickItem *>("findBar");
        auto *query = window->findChild<QQuickItem *>("findQuery");
        auto *view = window->findChild<QQuickItem *>("documentView");
        QVERIFY(bar && query && view);
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(query->hasActiveFocus());
        QInputMethodEvent search;
        search.setCommitString("łódź");
        QCoreApplication::sendEvent(window, &search);
        QTRY_COMPARE(page->selectedText(), QString("Łódź"));
        QTRY_VERIFY(visibleSelection());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(page->selectedText(), QString("ŁÓDŹ"));
        QTRY_COMPARE(page->pageNumber(), page->pageCount());
        QTRY_VERIFY(view->property("contentY").toReal() > 0);
        QTRY_VERIFY(visibleSelection());
        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        QTRY_COMPARE(page->selectedText(), QString("Łódź"));
        QTRY_COMPARE(page->pageNumber(), 1);
        QTRY_VERIFY(visibleSelection());
        query->setProperty("text", "nie ma \"tego\"");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(bar->property("missing").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        QVERIFY(!page->modified());

        click("nextPage");
        QTRY_COMPARE(page->pageNumber(), 2);
        QVERIFY(page->boundingRect().contains(page->caret().center()));
        QTest::keyClick(window, Qt::Key_PageUp, Qt::ControlModifier);
        QTRY_COMPARE(page->pageNumber(), 1);
        QTest::keyClick(window, Qt::Key_PageDown, Qt::ControlModifier);
        QTRY_COMPARE(page->pageNumber(), 2);
        QVERIFY(!page->modified());
        type("Test");
        QTRY_VERIFY(page->modified());
        for (int i = 0; i < 4; ++i)
            QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
        QTRY_COMPARE(page->selectedText(), QString("Test"));
        QTRY_COMPARE(page->pageNumber(), 2);
        QTRY_VERIFY(visibleSelection());
    }

    void continuousPages()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        page->insert(QString("Akapit do pomiaru strony\n").repeated(128) + "Koniec dokumentu");
        QTRY_VERIFY(page->pageCount() >= 3);
        QVERIFY(page->saveCopy("Przewijanie", "odt"));
        QVERIFY(page->open("Przewijanie.odt"));
        QTRY_VERIFY(page->caret().height() > 0);
        auto *view = window->findChild<QQuickItem *>("documentView");
        auto *number = window->findChild<QQuickItem *>("pageNumber");
        QVERIFY(view && number);
        const auto first = page->paper(1), second = page->paper(2);
        QVERIFY(first.bottom() < second.top() && second.bottom() < page->height());
        QVERIFY(!page->goToPage(0));
        QVERIFY(!page->goToPage(page->pageCount() + 1));
        const auto origin = page->caret();
        view->setProperty("contentY", second.top() - 230);
        QVERIFY(!window->grabWindow().isNull());
        QTRY_COMPARE(page->pageNumber(), 2);
        QCOMPARE(page->caret(), origin);
        QVERIFY(page->viewport().intersects(first) && page->viewport().intersects(second));
        const QPointF gap(first.center().x(), (first.bottom() + second.top()) / 2);
        QVERIFY(!page->onPaper(gap));
        const QPointF line(second.left() + origin.center().x() + 40, second.top() + origin.center().y());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, page->mapToScene(line).toPoint());
        QTRY_VERIFY(second.contains(page->caret().center()));
        QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier);
        QTRY_VERIFY(number->hasActiveFocus());
        type("3");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(page->paper(3).contains(page->caret().center()));
        QTRY_COMPARE(page->pageNumber(), 3);
        QTRY_VERIFY(page->viewport().contains(page->caret().center()));
        QVERIFY(!page->modified());
        type("Pomorze");
        QVERIFY(page->save());
        QVERIFY(page->open("Przewijanie.odt"));
        QTRY_VERIFY(page->caret().height() > 0);
        page->findText("Pomorze", false);
        QTRY_COMPARE(page->selectedText(), QString("Pomorze"));
        QTRY_COMPARE(page->pageNumber(), 3);
        QTRY_VERIFY(visibleSelection());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_VERIFY(page->selectedText().contains("Koniec dokumentu"));
        // The text is readable before the selection geometry reaches Qt.
        QTRY_VERIFY(!page->visibleHighlights().isEmpty()
                    && page->visibleHighlights().size() < page->selection().size());
        view->setProperty("contentY", 0);
        QVERIFY(!window->grabWindow().isNull());
        QTRY_COMPARE(page->pageNumber(), 1);
        QTRY_VERIFY(!page->visibleHighlights().isEmpty());
        for (const auto &mark : page->visibleHighlights())
            QVERIFY(page->paper(1).contains(mark.center()));
    }

    void mixedPdf()
    {
        {
            QPdfWriter file("/documents/Orientacja.pdf");
            file.setResolution(96);
            file.setPageSize(QPageSize(QPageSize::A4));
            QPainter painter(&file);
            painter.setFont(QFont("Liberation Sans", 18));
            painter.drawText(100, 145, "Pierwsza");
            file.setPageOrientation(QPageLayout::Landscape);
            QVERIFY(file.newPage());
            painter.drawText(100, 145, "Druga");
            file.setPageOrientation(QPageLayout::Portrait);
            QVERIFY(file.newPage());
            painter.drawText(100, 145, "Trzecia");
        }
        QVERIFY(page->open("Orientacja.pdf"));
        QCOMPARE(page->pageCount(), 3);
        QTRY_VERIFY(byName(window->contentItem(), "outlineEntry1"));
        QVERIFY(!window->grabWindow().isNull());
        click("outlineEntry1");
        QTRY_COMPARE(page->pageNumber(), 2);
        QVERIFY(page->paper(1).left() > page->paper(2).left());
        QCOMPARE(page->paper(1).width(), page->paper(3).width());
        page->findText("Trzecia", false);
        QTRY_COMPARE(page->pageNumber(), 3);
        QTRY_VERIFY(visibleSelection());
        QTest::keyClick(window, Qt::Key_Plus, Qt::ControlModifier);
        QTRY_VERIFY(page->zoom() > 1);
        QTRY_VERIFY(page->viewport().intersects(page->paper(3)));
        const auto second = page->paper(2);
        const auto point = second.topLeft() + QPointF(0.25 * second.width(), 0.125 * second.height());
        QVERIFY(page->goToPage(1));
        page->annotate(QRectF(point, QSizeF(22, 22)), "Na poziomej stronie", false);
        QCOMPARE(page->pageNumber(), 2);
        QCOMPARE(page->annotations().size(), 1);
        const auto mark = page->annotations().first().toMap()["area"].toRectF();
        QVERIFY(qAbs(mark.x() - 0.25) < 0.001 && qAbs(mark.y() - 0.125) < 0.001);
        QSignalSpy errors(page, &OfficePage::problem);
        page->annotate(QRectF(250, second.bottom() - 22, 45, 80), "", true);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(page->annotations().size(), 1);
        QVERIFY(page->saveCopy("Pozioma", "pdf"));
        QVERIFY(page->open("Pozioma.pdf"));
        QVERIFY(page->annotations().isEmpty());
        QTest::keyClick(window, Qt::Key_PageDown);
        QTRY_COMPARE(page->pageNumber(), 2);
        QCOMPARE(page->annotations().size(), 1);
        QTest::keyClick(window, Qt::Key_End);
        QTRY_COMPARE(page->pageNumber(), 3);
        QVERIFY(page->annotations().isEmpty());
    }

    void slashActions_data()
    {
        QTest::addColumn<QString>("format");
        QTest::newRow("odt") << QString("odt");
        QTest::newRow("docx") << QString("docx");
    }

    void slashActions()
    {
        QFETCH(QString, format);
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        auto *menu = window->findChild<QObject *>("slashMenu");
        auto *query = window->findChild<QQuickItem *>("slashQuery");
        QVERIFY(menu && query);
        type("/");
        QTRY_VERIFY(query->hasActiveFocus());
        type("nagl");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(page->hasActiveFocus());
        QTRY_VERIFY(page->modified());
        type("Raport");
        QTest::keyClick(window, Qt::Key_Return);
        type("12/03/2026 https://localhost");
        QTest::keyClick(window, Qt::Key_Return);
        type("/");
        QTRY_VERIFY(query->hasActiveFocus());
        type("tab");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(menu->property("table").toBool());
        QVERIFY(!window->grabWindow().isNull());
        if (format == "docx") {
            auto *rows = window->findChild<QQuickItem *>("tableRows");
            auto *cols = window->findChild<QQuickItem *>("tableColumns");
            QVERIFY(rows && cols);
            QTRY_VERIFY(rows->hasActiveFocus());
            QTest::keyClick(window, Qt::Key_Up);
            QCOMPARE(rows->property("value").toInt(), 4);
            QTest::keyClick(window, Qt::Key_Tab);
            QTRY_VERIFY(cols->hasActiveFocus());
            QTest::keyClick(window, Qt::Key_Down);
            QCOMPARE(cols->property("value").toInt(), 2);
            QTest::keyClick(window, Qt::Key_Return);
        } else {
            click("insertTable");
        }
        QTRY_VERIFY(page->hasActiveFocus());
        type("Wynik");
        QTRY_VERIFY(page->tools().value("Undo").toBool());
        QVERIFY(page->saveCopy("Raport", format));
        if (format == "docx") verifyCommands(format, 4, 2);
        else verifyCommands(format, 3, 3);
        QVERIFY(page->open("Raport." + format));
        QTRY_VERIFY(page->caret().height() > 0);
        page->findText("Wynik", false);
        QTRY_COMPARE(page->selectedText(), QString("Wynik"));
        page->findText("12/03/2026", false);
        QTRY_COMPARE(page->selectedText(), QString("12/03/2026"));
    }

    void tablePicker()
    {
        auto *menu = window->findChild<QObject *>("slashMenu");
        auto *query = window->findChild<QQuickItem *>("slashQuery");
        auto *grid = window->findChild<QQuickItem *>("tableGrid");
        auto *size = window->findChild<QQuickItem *>("tableSize");
        QVERIFY(menu && query && grid && size);
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        type("/tab 31x4");
        QTRY_VERIFY(menu->property("badSize").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(query->hasActiveFocus() && !page->modified());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        type("nagl");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(page->hasActiveFocus());
        type("Plan tygodnia");
        QTest::keyClick(window, Qt::Key_Return);
        type("/tab");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(grid->isVisible());
        QVERIFY(!window->grabWindow().isNull());
        const auto point = grid->mapToScene(QPointF(grid->width() * 4.5 / 12, grid->height() * 5.5 / 8)).toPoint();
        QTest::mouseMove(window, point);
        QTRY_COMPARE(size->property("text").toString(), "6 × 5");
        if (qEnvironmentVariableIsSet("MZ_GALLERY"))
            QVERIFY(window->grabWindow().save("/documents/grid.png"));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(page->tools().value("InTable").toBool());
        QVERIFY(page->saveCopy("Siatka", "odt"));
        verifyCommands("odt", 6, 5, "Siatka");
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY(!page->tools().value("InTable").toBool());
        QTest::keyClick(window, Qt::Key_Slash, Qt::ControlModifier);
        QTRY_VERIFY(query->hasActiveFocus());
        type("tab 9x2");
        QTRY_VERIFY(menu->property("sized").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(page->tools().value("InTable").toBool());
        type("Pierwsze spotkanie");
        QVERIFY(page->saveCopy("Tabela ze skrótu", "docx"));
        verifyCommands("docx", 9, 2, "Tabela ze skrótu");
        QVERIFY(page->open("Tabela ze skrótu.docx"));
        page->findText("Pierwsze spotkanie", false);
        QTRY_COMPARE(page->selectedText(), QString("Pierwsze spotkanie"));
    }

    void editTable()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        QTest::keyClick(window, Qt::Key_1, Qt::ControlModifier | Qt::AltModifier);
        type("Raport");
        QTest::keyClick(window, Qt::Key_Return);
        page->insertTable(2, 3);
        QTRY_VERIFY(page->tools().value("InTable").toBool());
        auto *query = window->findChild<QQuickItem *>("slashQuery");
        QVERIFY(query);
        const auto run = [&](const QString &command) {
            QTest::keyClick(window, Qt::Key_Slash, Qt::ControlModifier);
            QTRY_VERIFY(query->hasActiveFocus());
            type(command);
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(page->hasActiveFocus());
        };
        run("wiersz");
        run("kolumna");
        type("Dane");
        QVERIFY(page->saveCopy("Tabela", "odt"));
        verifyCommands("odt", 3, 4, "Tabela");
        run("usun wiersz");
        run("usun kolumn");
        QVERIFY(page->saveCopy("Tabela po zmianach", "docx"));
        verifyCommands("docx", 2, 3, "Tabela po zmianach");
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        type("Pierwsza");
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        type("Druga");
        QTRY_COMPARE(page->pageCount(), 2);
    }

    void spreadsheet_data()
    {
        QTest::addColumn<QString>("format");
        QTest::newRow("ods") << QString("ods");
        QTest::newRow("xlsx") << QString("xlsx");
    }

    void spreadsheet()
    {
        QFETCH(QString, format);
        QVERIFY(page->open(":cells"));
        QVERIFY(page->sheet());
        QTRY_VERIFY(page->caret().height() > 0);
        QTRY_COMPARE(page->formula(), "2");
        QVERIFY(!window->grabWindow().isNull());
        QTRY_VERIFY(!page->columns().isEmpty() && !page->rows().isEmpty());
        QCOMPARE(page->sheets(), QStringList({"Plan", "Dane"}));
        auto *input = window->findChild<QQuickItem *>("formula");
        QVERIFY(input);
        type("7");
        QTRY_VERIFY(input->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(page->address(), "A2");
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(page->address(), "A3");
        QTRY_COMPARE(page->formula(), "=SUM(A1:A2)");
        QTRY_COMPARE(page->selectedText().trimmed(), "10");
        const auto firstCell = QPointF(page->caret().width() / 2, page->caret().height() / 2);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, page->mapToScene(firstCell).toPoint());
        QTRY_COMPARE(page->address(), "A1");
        QTRY_COMPARE(page->formula(), "7");
        QVERIFY(page->goTo("C2"));
        QTRY_COMPARE(page->address(), "C2");
        type("=A3*2");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(page->address(), "C3");
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(page->formula(), "=A3*2");
        QTRY_COMPARE(page->selectedText().trimmed(), "20");
        QTest::keyClick(window, Qt::Key_F2);
        QTRY_VERIFY(input->hasActiveFocus());
        type("9");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        QCOMPARE(page->formula(), "=A3*2");
        QVERIFY(page->saveCopy("Finanse", format));
        QVERIFY(page->open("Finanse." + format));
        QVERIFY(page->goTo("A3"));
        QTRY_COMPARE(page->formula(), "=SUM(A1:A2)");
        QTRY_COMPARE(page->selectedText().trimmed(), "10");
        QVERIFY(page->goTo("B1"));
        QTRY_COMPARE(page->selectedText().trimmed(), "2026-12-15");
        QVERIFY(!window->grabWindow().isNull());
        click("sheetTab1");
        QTRY_COMPARE(page->currentSheet(), 1);
        QTRY_COMPARE(page->formula(), "Łódź");
        QVERIFY(!page->modified());
        QTest::keyClick(window, Qt::Key_PageUp, Qt::ControlModifier);
        QTRY_COMPARE(page->currentSheet(), 0);
        QVERIFY(!window->grabWindow().isNull());
        QVERIFY(page->goTo("A1"));
        QTRY_COMPARE(page->address(), "A1");
        QVERIFY(page->setCell("9", 0));
        QTRY_COMPARE(page->formula(), "9");
        QVERIFY(page->goTo("C2"));
        QTRY_COMPARE(page->selectedText().trimmed(), "24");
        QVERIFY(page->save());
        QVERIFY(page->open("Finanse." + format));
        QVERIFY(page->goTo("C2"));
        QTRY_COMPARE(page->selectedText().trimmed(), "24");
        QVERIFY(page->goTo("B1"));
        QTRY_COMPARE(page->selectedText().trimmed(), "2026-12-15");
        QVERIFY(!page->goTo("XFE12"));
        QVERIFY(!page->goTo("A0"));
        QVERIFY(!window->grabWindow().isNull());
        click("addSheet");
        QTRY_COMPARE(page->sheets().size(), 3);
    }

    void sheetRanges_data() { spreadsheet_data(); }

    void rapidSheetInput()
    {
        QVERIFY(page->open(":cells"));
        QTRY_COMPARE(page->formula(), "2");
        QVERIFY(page->goTo("A1:A3"));
        QTRY_COMPARE(page->address(), "A1:A3");
        QTest::keyClick(window, Qt::Key_F2);
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(!page->modified());
        // No intervening event loop, including when both sheets report A1.
        page->setSheet(1);
        page->setSheet(0);
        for (int i = 1; i <= 8; ++i) {
            QVERIFY(page->goTo("D" + QString::number(i)));
            QVERIFY(page->setCell(QString::number(i), 0));
        }
        QVERIFY(page->saveCopy("Szybkie wpisywanie", "xlsx"));
        QVERIFY(page->open("Szybkie wpisywanie.xlsx"));
        QVERIFY(page->goTo("D1:D8"));
        QTRY_COMPARE(page->selectedText().trimmed(), "1\n2\n3\n4\n5\n6\n7\n8");
        QVERIFY(page->goTo("A1:A3"));
        QTRY_COMPARE(page->selectedText().trimmed(), "2\n3\n5");
        page->setSheet(1);
        QTRY_COMPARE(page->formula(), "Łódź");
    }

    void sheetRanges()
    {
        QFETCH(QString, format);
        QVERIFY(page->open(":cells"));
        QTRY_COMPARE(page->formula(), "2");
        QVERIFY(!window->grabWindow().isNull());
        auto *tab = byName(window->contentItem(), "sheetTab0");
        auto *input = window->findChild<QQuickItem *>("sheetName");
        auto *dialog = window->findChild<QObject *>("renameSheetDialog");
        auto *address = window->findChild<QQuickItem *>("cellAddress");
        QVERIFY(tab && input && dialog && address);
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                          tab->mapToScene(tab->boundingRect().center()).toPoint());
        QTRY_VERIFY(input->hasActiveFocus());
        input->setProperty("text", "dAnE");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!dialog->property("error").toString().isEmpty());
        QVERIFY(!page->renameSheet("a/b").isEmpty());
        QVERIFY(!page->renameSheet(QString(32, 'a')).isEmpty());
        QVERIFY(!page->modified());
        input->setProperty("text", "Plan Łódź");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(page->sheets().first(), "Plan Łódź");
        QTRY_VERIFY(page->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier);
        QTRY_VERIFY(address->hasActiveFocus());
        type("A1:A3");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(page->address(), "A1:A3");
        QTRY_VERIFY(page->tools().value("RangeSummary").toString().contains("Suma 10"));
        QVERIFY(page->goTo("C1"));
        QTRY_COMPARE(page->address(), "C1");
        QVERIFY(page->setCell("=A1*2", 0));
        QTRY_COMPARE(page->formula(), "=A1*2");
        QVERIFY(page->goTo("C1:C3"));
        QTRY_COMPARE(page->address(), "C1:C3");
        QTest::keyClick(window, Qt::Key_D, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText().trimmed(), "4\n6\n10");
        QVERIFY(page->goTo("C2:D2"));
        QTRY_COMPARE(page->address(), "C2:D2");
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText().trimmed(), "6\t0");
        QVERIFY(page->saveCopy("Zakresy", format));
        QVERIFY(page->open("Zakresy." + format));
        QCOMPARE(page->sheets(), QStringList({"Plan Łódź", "Dane"}));
        QVERIFY(page->goTo("C3"));
        QTRY_COMPARE(page->formula(), "=A3*2");
        QTRY_COMPARE(page->selectedText().trimmed(), "10");
        QVERIFY(page->goTo("D2"));
        QTRY_COMPARE(page->formula(), "=B2*2");
        QTest::keyClick(window, Qt::Key_D, Qt::ControlModifier);
        QVERIFY(!page->modified());
    }

    void autoSum_data() { spreadsheet_data(); }

    void autoSum()
    {
        QFETCH(QString, format);
        QVERIFY(page->open(":cells"));
        QTRY_COMPARE(page->formula(), "2");
        auto *input = window->findChild<QQuickItem *>("formula");
        QVERIFY(input);
        QVERIFY(!window->grabWindow().isNull());
        QSignalSpy errors(page, &OfficePage::problem);
        QVERIFY(page->goTo("A1:A2")); // A3 already contains a formula.
        QTRY_COMPARE(page->address(), "A1:A2");
        click("autoSum");
        QTRY_COMPARE(errors.count(), 1);
        QTRY_COMPARE(page->address(), "A1:A2");
        QVERIFY(!page->modified());
        QVERIFY(page->goTo("A1:B2"));
        QTRY_COMPARE(page->address(), "A1:B2");
        page->autoSum();
        QCOMPARE(errors.count(), 2);
        QVERIFY(page->goTo("H15"));
        QTRY_COMPARE(page->address(), "H15");
        page->autoSum();
        QCOMPARE(errors.count(), 3);
        QVERIFY(!page->modified());

        QVERIFY(page->goTo("A1:A3"));
        QTRY_COMPARE(page->address(), "A1:A3");
        click("autoSum");
        QCOMPARE(errors.count(), 3);
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(page->address(), "A4");
        QCOMPARE(input->property("text").toString(), "=SUM(A1:A3)");
        QVERIFY(!page->modified());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        QVERIFY(!page->modified());
        QVERIFY(page->formula().isEmpty());

        // A single cell uses Calc's suggested range. Its native editor must
        // have been cancelled before focus moves to the formula bar.
        QTest::keyClick(window, Qt::Key_Equal, Qt::AltModifier);
        QCOMPARE(errors.count(), 3);
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(input->property("text").toString(), "=SUM(A3:A3)");
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(!page->modified());
        QVERIFY(page->formula().isEmpty());
        QVERIFY(page->goTo("A1:A3"));
        page->autoSum(); // Deliberately do not wait for the next frame.
        QCOMPARE(errors.count(), 3);
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(input->property("text").toString(), "=SUM(A1:A3)");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(page->address(), "A5");
        QVERIFY(page->goTo("A4"));
        QTRY_COMPARE(page->selectedText().trimmed(), "10");
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY(page->formula().isEmpty());
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_COMPARE(page->formula(), "=SUM(A1:A3)");

        // A formula can display no text. Such a cell is still occupied.
        QVERIFY(page->goTo("C3"));
        QVERIFY(page->setCell("=\"\"", 0));
        QTRY_COMPARE(page->formula(), "=\"\"");
        QVERIFY(page->goTo("C1:C2"));
        page->autoSum();
        QCOMPARE(errors.count(), 4);
        QVERIFY(page->goTo("C3"));
        QTRY_COMPARE(page->formula(), "=\"\"");

        QVERIFY(page->goTo("Y1"));
        QVERIFY(page->setCell("4", 0));
        QVERIFY(page->goTo("Z1"));
        QVERIFY(page->setCell("7", 0));
        QVERIFY(page->goTo("Y1:Z1"));
        QTRY_COMPARE(page->address(), "Y1:Z1");
        QTest::keyClick(window, Qt::Key_Equal, Qt::AltModifier);
        QTRY_VERIFY(input->hasActiveFocus());
        QCOMPARE(page->address(), "AA1");
        QCOMPARE(input->property("text").toString(), "=SUM(Y1:Z1)");
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(page->saveCopy("Autosuma", format));
        QVERIFY(page->open("Autosuma." + format));
        QVERIFY(page->goTo("AA1"));
        QTRY_COMPARE(page->formula(), "=SUM(Y1:Z1)");
        QTRY_COMPARE(page->selectedText().trimmed(), "11");
        QVERIFY(page->goTo("A3"));
        QTRY_COMPARE(page->formula(), "=SUM(A1:A2)");
        QVERIFY(page->goTo("A4"));
        QTRY_COMPARE(page->selectedText().trimmed(), "10");
    }

    void pdfTools()
    {
        QVERIFY(page->open(":plan"));
        QTRY_VERIFY(page->caret().height() > 0);
        QVERIFY(page->saveCopy("Próba", "pdf"));
        const auto source = bytes("Próba.pdf");
        QVERIFY(source.startsWith("%PDF"));
        QVERIFY(page->open("Próba.pdf"));
        QVERIFY(page->pdf());
        QVERIFY(page->canAnnotate());
        QSignalSpy found(page, &OfficePage::searchResult);
        page->findText("Plan", false);
        QVERIFY(found.last()[1].toBool());
        QTRY_VERIFY(visibleSelection());
        QVERIFY(!page->replacePdf("Nie ma takiego napisu", "Tekst"));
        QVERIFY(!page->modified());
        QSignalSpy err(page, &OfficePage::problem);
        QVERIFY2(page->replacePdf("Plan na środę", "Pan na środę"), err.isEmpty() ? "error" : qPrintable(err.last()[0].toString()));
        QVERIFY(page->modified());
        page->findText("Plan", false);
        QVERIFY(!found.last()[1].toBool());
        page->findText("Pan", false);
        QVERIFY(found.last()[1].toBool());
        const auto area = page->selection().first();
        page->annotate(area, "", true);
        page->annotate(QRectF(40, 260, 22, 22), "Uwagi z Łodzi", false);
        QCOMPARE(page->annotations().size(), 2);
        QVERIFY(page->saveCopy("Wersja", "pdf"));
        QVERIFY(page->open("Wersja.pdf"));
        QCOMPARE(page->annotations().size(), 2);
        QCOMPARE(page->annotations().last().toMap()["text"].toString(), "Uwagi z Łodzi");
        page->findText("Pan", false);
        QVERIFY(found.last()[1].toBool());
        page->findText("Plan", false);
        QVERIFY(!found.last()[1].toBool());
        page->removeAnnotation(1);
        page->removeAnnotation(0);
        QCOMPARE(page->annotations().size(), 0);
        QVERIFY(page->saveCopy("Bez uwag", "pdf"));
        QVERIFY(page->open("Bez uwag.pdf"));
        QCOMPARE(page->annotations().size(), 0);
        QCOMPARE(bytes("Próba.pdf"), source);
    }

    void immediateSave()
    {
        // Never wait for a repaint between the last character and the save.
        // The user can press Ctrl+S or a recovery timer can fire right there.
        for (int i = 0; i < 4; ++i) {
            QVERIFY(page->open(":blank"));
            QTRY_VERIFY(page->caret().height() > 0);
            const auto text = QString("Szkic %1. Trasa Łódź – Gdańsk. Ostatnie słowo.").arg(i);
            type(text);
            if (i % 2 == 0) {
                QVERIFY(page->checkpoint());
                const auto drafts = page->drafts();
                QCOMPARE(drafts.size(), 1);
                QVERIFY(page->open(":draft/" + drafts.first()));
            } else {
                const auto name = QString("Szybki zapis %1").arg(i);
                QVERIFY(page->saveCopy(name, "docx"));
                QVERIFY(page->open(name + ".docx"));
            }
            QTRY_VERIFY(page->caret().height() > 0);
            QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
            QTRY_COMPARE(page->selectedText(), text);
        }
    }

    void safeSaveAndRecovery()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        type("Szkic");
        QTRY_VERIFY(page->modified());
        QVERIFY(page->checkpoint());
        const auto drafts = page->drafts();
        QVERIFY(!drafts.isEmpty());
        QVERIFY(!FileStore::claimDraft(drafts.first()));
        QVERIFY(page->open(":draft/" + drafts.first()));
        QVERIFY(page->modified());
        QTRY_VERIFY(page->caret().height() > 0);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), "Szkic");
        QVERIFY(!page->saveCopy("../wyjście", "odt"));
        QVERIFY(page->saveCopy("Tekst", "odt"));
        QVERIFY(!page->drafts().contains(drafts.first()));
        auto first = bytes("Tekst.odt");
        type("Druga wersja");
        QTRY_VERIFY(page->modified());
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
        QTRY_VERIFY(!page->modified());
        QCOMPARE(bytes(".mz-backup/Tekst.odt"), first);
        QFile other("/documents/Tekst.odt");
        QVERIFY(other.open(QIODevice::WriteOnly | QIODevice::Truncate));
        other.write("Zmieniono poza aplikacją");
        other.close();
        type("!");
        QVERIFY(!page->save());
        QVERIFY(page->modified());
        QVERIFY(!page->open("Tekst.odt"));
        QVERIFY(page->modified());
        QCOMPARE(bytes("Tekst.odt"), QByteArray("Zmieniono poza aplikacją"));
        QVERIFY(page->saveCopy("Ratunek", "odt"));
        QVERIFY(page->open(":home"));
        QVERIFY(!page->ready());
        QVERIFY(!window->grabWindow().isNull());
        click("homeSheet");
        QTRY_VERIFY(page->sheet());
    }

    void examples()
    {
        auto capture = [this](const QString &name) {
            QTest::qWait(130);
            const auto view = window->grabWindow();
            QVERIFY(!view.isNull());
            if (qEnvironmentVariableIsSet("MZ_GALLERY"))
                QVERIFY(view.save("/documents/" + name + ".png"));
        };
        // Populate the local file list through the same export and open paths
        // as a user. The gallery never reads the real workspace.
        QVERIFY(page->open(":plan"));
        QVERIFY(page->saveCopy("Plan na środę", "pdf"));
        QVERIFY(page->open(":budget"));
        QVERIFY(page->saveCopy("Budżet pracowni", "ods"));
        QVERIFY(page->open(":plan"));
        QVERIFY(page->saveCopy("Plan na środę", "odt"));
        QVERIFY(page->open("Plan na środę.odt"));
        QTRY_VERIFY(page->caret().height() > 0);
        QTRY_VERIFY(byName(window->contentItem(), "outlineEntry1"));
        QVERIFY(!window->grabWindow().isNull());
        click("outlineEntry1");
        QTRY_VERIFY(page->caret().top() > 120);
        page->findText("zimowego katalogu", false);
        QTRY_COMPARE(page->selectedText(), "zimowego katalogu");
        QTRY_VERIFY(visibleSelection());
        if (qEnvironmentVariableIsSet("MZ_GALLERY")) {
            QTRY_VERIFY(page->tools().contains("WordCount"));
            QTRY_COMPARE(page->tools().value("FontHeight").toString(), "12");
            QTRY_COMPARE(page->tools().value("CharFontName").toString(), "Adwaita Sans");
        }
        capture("writer");
        QVERIFY(page->open(":plan"));
        QTRY_VERIFY(page->caret().height() > 0);
        const auto start = page->caret().x();
        QTest::keyClick(window, Qt::Key_End);
        QTRY_VERIFY(page->caret().x() > start + 120);
        QTest::keyClick(window, Qt::Key_Slash, Qt::ControlModifier);
        QTRY_VERIFY(window->findChild<QQuickItem *>("slashQuery")->hasActiveFocus());
        capture("commands");
        QTest::keyClick(window, Qt::Key_Backspace);
        QTRY_VERIFY(page->hasActiveFocus());
        QVERIFY(page->open("Budżet pracowni.ods"));
        QTRY_VERIFY(page->caret().height() > 0);
        QVERIFY(page->goTo("E10"));
        QTRY_COMPARE(page->address(), "E10");
        QTRY_VERIFY(page->formula().startsWith("=SUM"));
        if (qEnvironmentVariableIsSet("MZ_GALLERY"))
            QTRY_VERIFY(page->tools().contains("CharFontName"));
        capture("sheet");
        QVERIFY(page->saveCopy("Budżet pracowni", "xlsx"));
        QVERIFY(page->open("Plan na środę.pdf"));
        page->findText("Przed spotkaniem", false);
        QVERIFY(!page->selection().isEmpty());
        const auto target = page->selection().first();
        page->findText("zzz", false);
        page->annotate(target, "", true);
        page->annotate(QRectF(40, target.y(), 22, 22), "Do sprawdzenia", false);
        capture("pdf");
        QVERIFY(page->open(":plan"));
        QVERIFY(page->saveCopy("Harmonogram", "docx"));
        QVERIFY(page->open(":home"));
        capture("home");
        click("homeNew");
        QTRY_VERIFY(page->ready() && !page->pdf() && !page->sheet());
    }

    void bulkReplace()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        const auto initial = QString("kot kot Kot kotek Łódź.\nDrugi kot");
        page->insert(initial);
        QVERIFY(page->saveCopy("Koty", "odt"));
        QVERIFY(!page->replaceAll("nieistniejące", "zamiana", false, false));
        QVERIFY(!page->modified());
        QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
        auto *bar = window->findChild<QQuickItem *>("findBar");
        auto *query = window->findChild<QQuickItem *>("findQuery");
        auto *to = window->findChild<QQuickItem *>("replacement");
        QVERIFY(bar && query && to);
        QTRY_VERIFY(query->hasActiveFocus() && to->isVisible());
        const auto oldSize = window->size();
        window->resize(720, 600);
        type("kot");
        to->setProperty("text", "pies");
        QVERIFY(!window->grabWindow().isNull());
        QTRY_VERIFY(bar->width() <= window->width());
        click("wholeWords");
        click("matchCase");
        QTRY_COMPARE(page->selectedText(), QString("kot"));
        QVERIFY(!window->grabWindow().isNull());
        click("replaceAll");
        QTRY_VERIFY(page->hasActiveFocus());
        QVERIFY(page->modified());
        window->resize(oldSize);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), QString("pies pies Kot kotek Łódź.\nDrugi pies"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY(!page->selectedText().contains("pies"));
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), initial);
        QVERIFY(page->replaceAll("kot", "KOT", false, true));
        QVERIFY(page->saveCopy("Zamiany", "docx"));
        QVERIFY(page->open("Zamiany.docx"));
        QTRY_VERIFY(page->caret().height() > 0);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), QString("KOT KOT KOT kotek Łódź.\nDrugi KOT"));
        QVERIFY(page->replaceAll("Łódź", "", true, true));
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), QString("KOT KOT KOT kotek .\nDrugi KOT"));
    }

    void textTools()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        type("Zima nad rzeką");
        QTRY_VERIFY(page->modified());
        QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
        auto *query = window->findChild<QQuickItem *>("findQuery");
        auto *to = window->findChild<QQuickItem *>("replacement");
        QVERIFY(query && to);
        QTRY_VERIFY(query->hasActiveFocus() && to->isVisible());
        type("zima");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(page->selectedText(), "Zima");
        to->setProperty("text", "Wiosna");
        QVERIFY(!window->grabWindow().isNull());
        click("replaceOne");
        QTRY_VERIFY(page->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), "Wiosna nad rzeką");
        page->apply("size", "18");
        QTRY_COMPARE(page->tools().value("FontHeight").toString(), "18");
        page->apply("font", "Liberation Serif");
        QTRY_COMPARE(page->tools().value("CharFontName").toString(), "Liberation Serif");
        // Deliberately send this whole sequence without waiting for a frame.
        QTest::keyClick(window, Qt::Key_End);
        QTest::keyClick(window, Qt::Key_Return);
        type("/");
        auto *slash = window->findChild<QQuickItem *>("slashQuery");
        QVERIFY(slash && slash->hasActiveFocus());
        type("usr/local");
        QTRY_VERIFY(page->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), QString("Wiosna nad rzeką\n/usr/local"));
    }

    void literalSlash()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        auto *query = window->findChild<QQuickItem *>("slashQuery");
        QVERIFY(query);
        type("/usr/local /");
        QTRY_VERIFY(query->hasActiveFocus());
        type("tab");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(page->hasActiveFocus());
        type(" /");
        QTRY_VERIFY(query->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Backspace);
        QTRY_VERIFY(page->hasActiveFocus());
        type("12/03/2026 https://localhost");
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTRY_COMPARE(page->selectedText(), QString("/usr/local /tab 12/03/2026 https://localhost"));
    }

    void failedWrite()
    {
        QVERIFY(page->open(":blank"));
        QTRY_VERIFY(page->caret().height() > 0);
        type("Nienaruszony");
        QVERIFY(page->saveCopy("Pierwszy", "odt"));
        const auto original = bytes("Pierwszy.odt");
        const auto hash = FileStore::digest("/documents/Pierwszy.odt");
        QVERIFY(!hash.isEmpty());
        for (bool reportedSuccess : {false, true}) {
            const auto failure = FileStore::publish("Pierwszy.odt", hash, [reportedSuccess](const QString &path) {
                QFile partial(path);
                if (!partial.open(QIODevice::WriteOnly))
                    return false;
                partial.write("PK");
                return reportedSuccess;
            });
            QVERIFY(!failure.isEmpty());
            QCOMPARE(bytes("Pierwszy.odt"), original);
        }
        // All members are present but the end of the ZIP directory is lost.
        QVERIFY(original.size() > 22);
        const auto truncated = FileStore::publish("Pierwszy.odt", hash, [&original](const QString &path) {
            QFile partial(path);
            return partial.open(QIODevice::WriteOnly)
                && partial.write(original.constData(), original.size() - 22) == original.size() - 22;
        });
        QVERIFY(!truncated.isEmpty());
        QCOMPARE(bytes("Pierwszy.odt"), original);
        QVERIFY(PublicationTest::preservesConcurrentFile("/documents/Pierwszy.odt"));
        QVERIFY(QFile::link("/documents/Pierwszy.odt", "/documents/Skrót.odt"));
        QVERIFY(!page->saveCopy("Skrót", "odt"));
        QVERIFY(!page->open("Skrót.odt"));
        QCOMPARE(bytes("Pierwszy.odt"), original);
    }

    void scrollSheet()
    {
        QVERIFY(page->open(":sheet"));
        QTRY_VERIFY(page->caret().height() > 0);
        QVERIFY(page->goTo("Q90"));
        QTRY_COMPARE(page->address(), "Q90");
        QTRY_VERIFY(page->viewport().contains(page->caret().center()));
        QVERIFY(!window->grabWindow().isNull());
        QVERIFY(!page->rows().isEmpty() && !page->columns().isEmpty());
        QVERIFY(page->setCell("42", 0));
        QTRY_COMPARE(page->formula(), "42");
        QTest::keyClick(window, Qt::Key_Delete);
        QTRY_VERIFY(page->formula().isEmpty());
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_COMPARE(page->formula(), "42");
        QVERIFY(page->goTo("A1"));
        QTRY_COMPARE(page->address(), "A1");
        QTRY_VERIFY(page->viewport().contains(page->caret().center()));
    }
};

int runEditor(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    EditorTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "editor.moc"
