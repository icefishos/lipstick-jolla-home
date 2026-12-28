#include "voicecallagent.h"

VoiceCallInterface::VoiceCallInterface(const QString &service, const QString &path,
                                       const QDBusConnection &connection, QObject *parent)
    : QDBusAbstractInterface(service, path, "org.bluez.VoiceCall", connection, parent)
{
}
