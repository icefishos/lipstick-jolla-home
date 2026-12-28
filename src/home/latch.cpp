// SPDX-License-Identifier: LGPL-2.1-only

#include "latch.h"

Latch::Latch(QObject *parent)
    : QObject(parent)
{
}

Latch::~Latch() = default;

void Latch::classBegin()
{
}

void Latch::componentComplete()
{
    m_complete = true;
}

bool Latch::value() const
{
    return m_value;
}

void Latch::setValue(bool value)
{
    if (m_value != value && (!m_complete || m_value != m_latchOn)) {
        m_value = value;
        emit valueChanged();
    }
}

bool Latch::latchOn() const
{
    return m_latchOn;
}

void Latch::setLatchOn(bool latchOn)
{
    if (m_latchOn != latchOn) {
        m_latchOn = latchOn;
        emit latchOnChanged();
    }
}

void Latch::reset()
{
    if (m_value != m_latchOn) {
        m_value = m_latchOn;
        emit valueChanged();
    }
}
