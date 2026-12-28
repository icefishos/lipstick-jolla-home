// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDBusContext>
#include <QObject>
#include <policyvalue.h>

class ScreenshotDBusService : public QObject, protected QDBusContext
{
    Q_OBJECT

public:
    explicit ScreenshotDBusService(QObject *parent = nullptr);
    ~ScreenshotDBusService() override;

public slots:
    void saveScreenshot(const QString &path);

private:
    bool callerAllowed(uint &pid) const;
    Sailfish::PolicyValue m_screenshotPolicy;
};
