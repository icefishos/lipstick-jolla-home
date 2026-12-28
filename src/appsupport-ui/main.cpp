// SPDX-License-Identifier: LGPL-2.1-only

#include <QDebug>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTranslator>

#include <lipstickqmlpath.h>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QmlPath::append(QLatin1String("/usr/share/lipstick-appsupport-ui/"));

    QTranslator engineeringEnglish;
    engineeringEnglish.load("lipstick-jolla-home_eng_en", "/usr/share/translations");
    app.installTranslator(&engineeringEnglish);

    QTranslator translator;
    translator.load(QLocale(), "lipstick-jolla-home", "-", "/usr/share/translations");
    app.installTranslator(&translator);

    QQmlEngine engine;
    QObject::connect(&engine, &QQmlEngine::quit, &app, &QGuiApplication::quit);

    QQmlComponent component(&engine, QmlPath::to("main.qml"));
    if (!component.isReady()) {
        qDebug() << component.errorString();
        return -1;
    }
    component.create();
    return app.exec();
}
