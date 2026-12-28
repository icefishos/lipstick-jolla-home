// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QTimer>
#include <policy/resource-set.h>

class ShutterKeyHandler : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)

public:
    explicit ShutterKeyHandler(QObject *parent = nullptr);
    ~ShutterKeyHandler() override;

    bool enabled() const;
    void setEnabled(bool enabled);

signals:
    void enabledChanged();
    void pressAndHold();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void resourceGained(QList<ResourcePolicy::ResourceType>);
    void resourceLost();

private:
    bool m_enabled = false;
    bool m_resourceGranted = false;
    QTimer m_timer;
    ResourcePolicy::ResourceSet *m_resources;
};
