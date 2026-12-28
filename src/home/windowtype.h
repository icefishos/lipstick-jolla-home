// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QObject>

class WindowType : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    enum Type {
        Internal,
        Application,
        Dialog,
        Alarm,
        PartnerSpace,
        Camera,
        Wallpaper,
    };
    Q_ENUM(Type)
};
