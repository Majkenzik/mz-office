#include "OfficePage.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#ifdef Q_OS_MACOS
#include "MacPicker.h"
#include "PlatformPaths.h"
#include <QApplication>
#include <QScreen>
#include <QTemporaryDir>
#ifdef MZ_MAC_SMOKE_TEST
int macSmokeTest(QQuickWindow *window);
#endif
#else
#include <QSocketNotifier>
#include <unistd.h>

class FilePicker : public QObject
{
    Q_OBJECT
    QSocketNotifier input{STDIN_FILENO, QSocketNotifier::Read};
public:
    FilePicker()
    {
        input.setEnabled(false);
        connect(&input, &QSocketNotifier::activated, this, [this] {
            input.setEnabled(false);
            char status = 'E';
            if (::read(STDIN_FILENO, &status, 1) != 1)
                status = 'E';
            emit finished(QString(QChar::fromLatin1(status)));
        });
    }
    Q_INVOKABLE void choose(bool pdf, bool image)
    {
        if (input.isEnabled() || !qEnvironmentVariableIsSet("MZ_PICKER"))
            return;
        const QByteArray command = image ? "MZ-IMAGE\n" : pdf ? "MZ-PDF\n" : "MZ-OPEN\n";
        if (::write(STDOUT_FILENO, command.constData(), command.size()) != command.size()) {
            emit finished("E");
            return;
        }
        input.setEnabled(true);
    }
signals:
    void finished(const QString &result);
};

#include "main.moc"
#endif

int runEditor(int argc, char **argv)
{
#ifdef Q_OS_MACOS
    qputenv("SAL_USE_VCLPLUGIN", "svp");
    qputenv("QV4_FORCE_INTERPRETER", "1");
    QApplication app(argc, argv);
    // Keep imported files on the same lifetime as the editor, independent
    // of library static destructors and even if QML fails to initialize.
    QTemporaryDir inbox;
    if (!inbox.isValid()) return 1;
    app.setProperty(PlatformPaths::inboxProperty, inbox.path() + "/");
    MacPicker picker;
#ifdef MZ_MAC_SMOKE_TEST
    if (app.arguments().contains("--self-test")) QStandardPaths::setTestModeEnabled(true);
#endif
#else
    QGuiApplication app(argc, argv);
    FilePicker picker;
#endif
    app.setApplicationName("MZ Office");
    app.setDesktopFileName("mz-office");
    app.setApplicationVersion(MZ_VERSION);
    app.setWindowIcon(QIcon(":/assets/icon.svg"));
    QQuickStyle::setStyle("Basic");
    qmlRegisterType<OfficePage>("MzOffice", 1, 0, "OfficePage");
    QQmlApplicationEngine engine;
#ifdef Q_OS_MACOS
    const auto path = PlatformPaths::documents();
    if (!QDir().mkpath(path)) return 1;
    QVariantMap initial{{"picker", QVariant::fromValue(&picker)}, {"location", path}};
    if (const auto *screen = app.primaryScreen()) {
        // Keep the title bar on the visible desktop, including on small displays.
        const auto available = screen->availableGeometry();
        const auto size = QSize(1160, 850).boundedTo(available.size() - QSize(40, 80))
            .expandedTo(QSize(720, 480));
        initial.insert("width", size.width());
        initial.insert("height", size.height());
        initial.insert("x", available.x() + qMax(0, (available.width() - size.width()) / 2));
        initial.insert("y", available.y() + qMax(0, (available.height() - size.height()) / 2));
    }
#else
    QVariantMap initial{{"initialFile", app.arguments().contains("--import") ? ":import" : ""},
                        {"location", qEnvironmentVariable("MZ_LOCATION", "documents/")}};
    if (qEnvironmentVariableIsSet("MZ_PICKER"))
        initial.insert("picker", QVariant::fromValue(&picker));
#endif
    engine.setInitialProperties(initial);
    engine.load(QUrl("qrc:/editor/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
#ifdef Q_OS_MACOS
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window) return 1;
    picker.attach(window);
#ifdef MZ_MAC_SMOKE_TEST
    if (app.arguments().contains("--self-test")) {
        int status = 1;
        QTimer::singleShot(0, window, [&] {
            status = macSmokeTest(window);
            QCoreApplication::exit(status);
        });
        app.exec();
        return status;
    }
#endif
#endif
    return app.exec();
}
