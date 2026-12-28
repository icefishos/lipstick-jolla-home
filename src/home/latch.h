// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QQmlParserStatus>

class Latch : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(bool value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(bool latchOn READ latchOn WRITE setLatchOn NOTIFY latchOnChanged)

public:
    explicit Latch(QObject *parent = nullptr);
    ~Latch() override;

    void classBegin() override;
    void componentComplete() override;

    bool value() const;
    void setValue(bool value);
    bool latchOn() const;
    void setLatchOn(bool latchOn);
    Q_INVOKABLE void reset();

signals:
    void valueChanged();
    void latchOnChanged();

private:
    bool m_value = false;
    bool m_latchOn = true;
    bool m_complete = false;
};
