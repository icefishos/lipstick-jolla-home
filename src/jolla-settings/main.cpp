// Reconstruction of the jolla-settings program (jolla-settings 1.2.5).
#include <QDebug>
#include <QDir>
#include <QGuiApplication>
#include <QQuickView>
#include <QScopedPointer>

#include <MDeclarativeCache>

Q_DECL_EXPORT int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(MDeclarativeCache::qApplication(argc, argv));
    QScopedPointer<QQuickView> view(MDeclarativeCache::qQuickView());

    QCoreApplication::setApplicationName("Settings");
    QCoreApplication::setOrganizationName(QStringLiteral("org.sailfishos"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("settings"));

    QString path;
    if (app->arguments().contains("-desktop")) {
        path = app->applicationDirPath() + QDir::separator();
    } else {
        path = QString("/usr/share/jolla-settings/");
    }

    view->setSource(QUrl::fromLocalFile(path + QLatin1String("settings.qml")));
    //% "Settings"
    view->setTitle(qtTrId("settings-ap-name"));

    if (view->status() == QQuickView::Error) {
        qWarning() << "Error loading QML";
        return 1;
    }

    if (!app->arguments().contains("-prestart")) {
        view->showFullScreen();
    }

    return app->exec();
}
