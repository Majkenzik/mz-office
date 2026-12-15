#pragma once

#include <QFile>
#include <QFileInfo>
#include <memory>
#include <QStringList>
#include <QVariantList>
#include <functional>

// Names are single components. Only the native Mac picker can authorize an external directory.
namespace FileStore {
using Export = std::function<bool(const QString &path)>;

QStringList files();
QVariantList headings(const QString &path, const QString &format);
QStringList drafts();
QString source(const QString &name);
QString outputName(QString base, const QString &format);
QByteArray digest(const QString &path);
bool validPackage(const QString &path, const QString &format, bool verifyOutput = false);
QString publish(const QString &name, const QByteArray &expectedDigest, const Export &write,
                const QString &directory = {});
std::unique_ptr<QFile> claimDraft(const QString &name);
QString checkpoint(const QString &name, const Export &write);
void removeDraft(const QString &name);
}
