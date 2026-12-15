#include "OfficePage.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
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

int runEditor(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("MZ Office");
    app.setDesktopFileName("mz-office");
    app.setApplicationVersion(MZ_VERSION);
    app.setWindowIcon(QIcon(":/assets/icon.svg"));
    QQuickStyle::setStyle("Basic");
    qmlRegisterType<OfficePage>("MzOffice", 1, 0, "OfficePage");
    FilePicker picker;
    QQmlApplicationEngine engine;
    QVariantMap initial{{"initialFile", app.arguments().contains("--import") ? ":import" : ""},
                        {"location", qEnvironmentVariable("MZ_LOCATION", "documents/")}};
    if (qEnvironmentVariableIsSet("MZ_PICKER"))
        initial.insert("picker", QVariant::fromValue(&picker));
    engine.setInitialProperties(initial);
    engine.load(QUrl("qrc:/editor/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}

#include "main.moc"
