// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>
#include <QVariant>

class AppBlacklist : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list CONSTANT)

public:
    explicit AppBlacklist(QObject *parent = nullptr);
    QVariantList list() const;

private:
    QVariantList m_list;
};
