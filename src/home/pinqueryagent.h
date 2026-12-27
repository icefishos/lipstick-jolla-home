#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusContext>
#include <QMap>
#include <QObject>
#include <QSharedPointer>
#include <QStringList>
#include <QTimer>

class HomeWindow;
class QOfonoManager;
class QOfonoExtModemManager;
class QOfonoSimManager;
class QOfonoExtSimInfo;

class PinQueryAgent : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(bool simPinRequired READ simPinRequired NOTIFY simPinRequiredChanged)
    Q_PROPERTY(bool simPinCompleted READ simPinCompleted WRITE setSimPinCompleted NOTIFY simPinCompletedChanged)
    Q_PROPERTY(SimStatus simStatus READ simStatus NOTIFY simStatusChanged)
    Q_PROPERTY(ModemStatus modemStatus READ modemStatus NOTIFY modemStatusChanged)
    Q_PROPERTY(QString modemPath READ modemPath NOTIFY modemPathChanged)
    Q_PROPERTY(QString simName READ simName)

public:
    enum SimStatus { SimUndefined, SimReady, NoSim };
    Q_ENUM(SimStatus)
    enum ModemStatus { ModemUndefined, ModemReady, NoModem };
    Q_ENUM(ModemStatus)
    enum WarningType { InsertionWarning, RemovalWarning };
    Q_ENUM(WarningType)

    explicit PinQueryAgent(QObject *parent = nullptr);
    ~PinQueryAgent() override;

    bool enabled() const;
    void setEnabled(bool enabled);
    bool simPinRequired() const;
    bool simPinCompleted() const;
    void setSimPinCompleted(bool completed);
    SimStatus simStatus() const;
    ModemStatus modemStatus() const;
    QString modemPath() const;
    QString simName() const;

signals:
    void enabledChanged();
    void simPinRequiredChanged();
    void simPinCompletedChanged();
    void simStatusChanged();
    void modemStatusChanged();
    void modemPathChanged();
    void showSimPinInput();
    void simNameChanged();
    void requestCanceled(const QString &modemPath);

private slots:
    void closeWindow();
    bool handleNextSimPin();
    void modemAdded(const QString &path);
    void modemRemoved(const QString &path);
    void managerAvailable(bool);
    void enabledModemsChanged(QStringList modems);
    void simStateChanged();
    void subscriberIdentityChanged(const QString &imsi);

public:
    Q_INVOKABLE bool isWindowVisible() const;
    Q_INVOKABLE bool skipSimPin();

private:
    friend class PinQueryAdaptor;
    bool authorizeRequest() const;
    void requestSimPin(const QString &modemPath);
    void setupWarningWindow(QString title, const QUrl &source);
    void showSimWarning(const QString &title, WarningType type);
    void showPinInput();
    void updateSimState();
    bool isSimExpected(const QString &modemPath) const;
    bool selectSim();

    HomeWindow *m_window = nullptr;
    QSharedPointer<QOfonoManager> m_manager;
    QSharedPointer<QOfonoExtModemManager> m_extendedManager;
    QMap<QString, QOfonoSimManager *> m_simManagers;
    QMap<QString, QOfonoExtSimInfo *> m_simInfo;
    QString m_requestedPath;
    QString m_unknownString;
    QStringList m_enabledModems;
    QStringList m_skippedModems;
    bool m_enabled = false;
    bool m_completed = false;
    bool m_pinAdvanceRequested = false;
    bool m_lastInitialModem = false;
    bool m_rebootOnSimInsert;
    bool m_warnOnSimRemove;
    ModemStatus m_modemStatus = ModemUndefined;
    QString m_path;
    QString m_simName;
    SimStatus m_simStatus;
    bool m_required;
    QTimer m_validityTimeout;
};

class PinQueryAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.jolla.PinQuery")
    Q_CLASSINFO("D-Bus Introspection", ""
        "  <interface name=\"com.jolla.PinQuery\">\n"
        "    <method name=\"requestSimPin\"/>\n"
        "    <method name=\"requestSimPin\">\n"
        "      <arg direction=\"in\" type=\"s\" name=\"modemPath\"/>\n"
        "    </method>\n"
        "    <signal name=\"requestCanceled\">\n"
        "      <arg direction=\"out\" type=\"s\" name=\"modemPath\"/>\n"
        "    </signal>\n"
        "  </interface>\n")

public:
    explicit PinQueryAdaptor(PinQueryAgent *agent);

public slots:
    void requestSimPin(const QString &modemPath);
    void requestSimPin();

signals:
    void requestCanceled(const QString &modemPath);
};
