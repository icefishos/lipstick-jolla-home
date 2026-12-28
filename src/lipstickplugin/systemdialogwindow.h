// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SYSTEMDIALOGWINDOW_H
#define SYSTEMDIALOGWINDOW_H

#include <QQmlParserStatus>
#include <QQuickWindow>

class SystemDialogWindow : public QQuickWindow, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_ENUMS(DialogCategory)
    Q_PROPERTY(DialogCategory category READ category WRITE setCategory NOTIFY categoryChanged)
    Q_PROPERTY(bool useDialogBackground READ useDialogBackground WRITE setUseDialogBackground)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
public:
    enum DialogCategory {
        Dialog,
        Alarm,
        Call
    };

    explicit SystemDialogWindow(QWindow *parent = 0);
    ~SystemDialogWindow();

    void classBegin() override;
    void componentComplete() override;

    DialogCategory category() const;
    void setCategory(DialogCategory category);

    void setTitle(const QString &title);

    bool useDialogBackground() const;
    void setUseDialogBackground(bool enabled);

signals:
    void categoryChanged();
    void titleChanged();

protected:
    bool event(QEvent *event) override;

private:
    void updateWindowCategory();

    DialogCategory m_category;
    bool m_useDialogBackground;
    bool m_complete;
};

#endif
