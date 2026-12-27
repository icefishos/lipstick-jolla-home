#pragma once

#include <QObject>

class HomeWindow;

class LockScreen : public QObject
{
    Q_OBJECT

public:
    explicit LockScreen(QObject *parent = nullptr);
    ~LockScreen() override;

private:
    HomeWindow *m_window;
};
