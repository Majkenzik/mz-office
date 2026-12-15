#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QTemporaryDir>

// The Linux launcher mounts exactly these directories inside Bubblewrap.
// A Mac bundle carries the engine and uses the app's own data container.
namespace PlatformPaths {
inline QString documents()
{
#ifdef Q_OS_MACOS
    static const QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + "/Dokumenty/";
    return path;
#else
    return QStringLiteral("/documents/");
#endif
}

inline QString incoming()
{
#ifdef Q_OS_MACOS
    static const QTemporaryDir directory;
    return directory.isValid() ? directory.path() + "/" : QString();
#else
    return QStringLiteral("/import/");
#endif
}

inline QByteArray engine()
{
#ifdef Q_OS_MACOS
    const auto path = QCoreApplication::applicationDirPath()
        + "/../Helpers/LibreOffice.app/Contents/Frameworks";
    return QDir::cleanPath(path).toUtf8();
#else
    return "/runtime/libreoffice/program";
#endif
}
}
