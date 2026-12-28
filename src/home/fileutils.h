// SPDX-License-Identifier: LGPL-2.1-only

#pragma once

#include <QDir>
#include <QFile>
#include <QObject>

class FileUtils : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE bool exists(const QString &fileName) { return QFile::exists(fileName); }
    Q_INVOKABLE void mkdir(const QString &path) { QDir().mkdir(path); }
    Q_INVOKABLE QString uniqueFileName(const QString &path, const QString &base);
};
