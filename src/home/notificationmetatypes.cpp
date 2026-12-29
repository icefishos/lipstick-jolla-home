// SPDX-License-Identifier: LGPL-2.1-only

#include "notificationgroup.h"

template __attribute__((noinline)) int qRegisterNormalizedMetaType<QList<QObject *>>(
        const QByteArray &, QList<QObject *> *, QtPrivate::MetaTypeDefinedHelper<QList<QObject *>, true>::DefinedType);

template __attribute__((noinline)) int qRegisterNormalizedMetaType<QList<uint>>(
        const QByteArray &, QList<uint> *, QtPrivate::MetaTypeDefinedHelper<QList<uint>, true>::DefinedType);
