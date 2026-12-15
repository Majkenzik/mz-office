#pragma once

#include <QPointer>
#include <QQuickWindow>
#include <QQueue>

class OfficePage;

class MacPicker final : public QObject
{
    Q_OBJECT
public:
    MacPicker();
    void attach(QQuickWindow *window);
    Q_INVOKABLE void choose(bool pdfOnly, bool image);
    Q_INVOKABLE bool saveAs(OfficePage *editor, bool pdfExport);
    Q_INVOKABLE void receivePending();

signals:
    void finished(const QString &result);
    void finderFile();

private:
    bool eventFilter(QObject *target, QEvent *event) override;
    QPointer<QQuickWindow> m_window;
    QQueue<QString> m_pending;
};
