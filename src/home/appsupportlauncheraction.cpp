// SPDX-License-Identifier: LGPL-2.1-only

#include "appsupportdbusclient.h"

#include <mremoteaction.h>

// The shipped action builder calls the shared map node destructor.
extern template __attribute__((noinline)) void QMapNode<QString, QVariant>::destroySubTree();

MRemoteAction AppSupportLauncherItem::launchAction(const QStringList &arguments) const
{
    const QVariantList parameters = QVariantList() << "android.intent.action.VIEW"
            << arguments.first() << mimeType << packageName << activityName << QString() << QVariantMap();
    return MRemoteAction("com.jolla.apkd", "/com/jolla/apkd", "com.jolla.apkd",
                         "launchIntent", parameters, nullptr);
}
