// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <usbmodeselector.h>

class HomeApplication;

class USBModeAgent : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool windowVisible READ windowVisible WRITE setWindowVisible NOTIFY windowVisibleChanged)

public:
    explicit USBModeAgent(HomeApplication *application);
    ~USBModeAgent() override;
    bool windowVisible() const;
    void setWindowVisible(bool visible);
    Q_INVOKABLE void setMode(const QString &mode);

signals:
    void windowVisibleChanged();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    void updateWindowVisibility();
    void showNotification(USBModeSelector::Notification type);
    void showError(const QString &code);
    void notificationClosed(uint id);
    void preparingModeChanged(const QString &mode);

    struct Private;
    Private *d;
};
