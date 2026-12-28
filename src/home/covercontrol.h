// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>

class CoverControl : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int status READ status WRITE setStatus NOTIFY statusChanged)

public:
    explicit CoverControl(QObject *parent = nullptr);

    int status() const;
    void setStatus(int status);

signals:
    void statusChanged();

private:
    int m_status = 0;
};
