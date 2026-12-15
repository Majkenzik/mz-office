#pragma once

#include "FileStore.h"
#include "PlatformPaths.h"
#include <QUuid>

namespace PublicationTest {
// A second writer creates the target after the preflight, while our valid
// document is being exported. The final rename must preserve the winner.
inline bool preservesConcurrentFile(const QString &source)
{
    const auto name = QUuid::createUuid().toString(QUuid::Id128) + "." + QFileInfo(source).suffix();
    const auto path = PlatformPaths::documents() + name;
    const QByteArray concurrent = "Created by another writer";
    bool created = false;
    const auto error = FileStore::publish(name, {}, [&](const QString &staging) {
        if (!QFile::copy(source, staging)) return false;
        QFile other(path);
        if (!other.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return false;
        created = other.write(concurrent) == concurrent.size() && other.flush();
        return created;
    });
    if (!created) return false;
    QFile result(path);
    const bool intact = result.open(QIODevice::ReadOnly) && result.readAll() == concurrent;
    result.close();
    return result.remove() && intact && !error.isEmpty();
}
}
