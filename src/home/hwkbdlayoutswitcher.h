// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QMap>
#include <QObject>
#include <QSet>

class MDConfItem;

class HWKbdLayoutSwitcher : public QObject
{
    Q_OBJECT

public:
    explicit HWKbdLayoutSwitcher(QObject *parent);
    ~HWKbdLayoutSwitcher() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void switchLayout();
    void showLayout(const QString &name);

    MDConfItem *m_enabledLayouts;
    MDConfItem *m_layout;
    QMap<QString, QString> m_layoutNames;
    QSet<int> m_pressedKeys;
    uint m_notificationId = 0;
};
