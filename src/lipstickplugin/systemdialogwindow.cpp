// SPDX-License-Identifier: LGPL-2.1-only

#include "systemdialogwindow.h"

#include <QGuiApplication>
#include <QPlatformSurfaceEvent>
#include <qpa/qplatformnativeinterface.h>

SystemDialogWindow::SystemDialogWindow(QWindow *parent)
    : QQuickWindow(parent)
    , m_category(Dialog)
    , m_useDialogBackground(false)
    , m_complete(false)
{
}

SystemDialogWindow::~SystemDialogWindow()
{
}

void SystemDialogWindow::classBegin()
{
    m_complete = false;
}

SystemDialogWindow::DialogCategory SystemDialogWindow::category() const
{
    return m_category;
}

void SystemDialogWindow::setCategory(DialogCategory category)
{
    if (!m_complete) {
        m_category = category;
        emit categoryChanged();
    }
}

void SystemDialogWindow::setTitle(const QString &title)
{
    if (this->title() != title) {
        QQuickWindow::setTitle(title);
        emit titleChanged();
    }
}

bool SystemDialogWindow::useDialogBackground() const
{
    return m_useDialogBackground;
}

void SystemDialogWindow::setUseDialogBackground(bool enabled)
{
    if (!m_complete)
        m_useDialogBackground = enabled;
}

void SystemDialogWindow::updateWindowCategory()
{
    QString category;
    switch (m_category) {
    case Dialog:
        category = QLatin1String("dialog");
        break;
    case Alarm:
        category = QLatin1String("alarm");
        break;
    case Call:
        category = QLatin1String("call");
        break;
    }

    if (QPlatformWindow *window = handle()) {
        QPlatformNativeInterface *native = QGuiApplication::platformNativeInterface();
        if (!category.isEmpty())
            native->setWindowProperty(window, QLatin1String("CATEGORY"), category);
        native->setWindowProperty(window, QLatin1String("USE_DIALOG_BACKGROUND"), m_useDialogBackground);
    }
}

void SystemDialogWindow::componentComplete()
{
    m_complete = true;
    updateWindowCategory();
}

bool SystemDialogWindow::event(QEvent *event)
{
    if (event->type() == QEvent::PlatformSurface
            && static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType()
                == QPlatformSurfaceEvent::SurfaceCreated) {
        updateWindowCategory();
    }
    return QQuickWindow::event(event);
}
