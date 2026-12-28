#ifndef QUICKACTIONREADER_H
#define QUICKACTIONREADER_H

#include <QDBusError>
#include <QDBusMessage>
#include <QObject>
#include <QVariantMap>

class QuickActionReader : public QObject
{
    Q_OBJECT
public:
    explicit QuickActionReader(QObject *parent = 0);
    ~QuickActionReader();

    // The action in the form that launcher items use.
    QString remoteAction(const QVariantMap &action);
    void triggerAction(const QVariantMap &action);

private slots:
    void triggerActionError(QDBusError error, QDBusMessage msg);

private:
    void callAction(const QVariantMap &action, const char *errorSlot);
    void showInStore(const QString &package);

    QList<QVariantMap> m_actions;
};

#endif
