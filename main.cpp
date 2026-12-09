#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QScopedPointer>
#include <QUrl>

#include <auroraapp.h>

#include "GameBridge.h"

int main(int argc, char* argv[])
{
    QScopedPointer<QGuiApplication> application(Aurora::Application::application(argc, argv));
    application->setOrganizationName(QStringLiteral("ru.arpolend"));
    application->setApplicationName(QStringLiteral("catan"));
    application->setApplicationVersion(QStringLiteral("1.0.0"));

    QScopedPointer<QQuickView> view(Aurora::Application::createView());
    GameBridge game;
    view->rootContext()->setContextProperty(QStringLiteral("game"), &game);
    view->setSource(QUrl(QStringLiteral("qrc:/qml/catan.qml")));
    view->show();

    return application->exec();
}
