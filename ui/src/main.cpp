#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QDir>
#include <cstdio>
#include "TransferManager.h"
#include "ServerManager.h"

static FILE* gLog = nullptr;
static void logMsg(const char* msg) {
    if (gLog) { fputs(msg, gLog); fputs("\n", gLog); fflush(gLog); }
    fputs(msg, stderr); fputs("\n", stderr);
}

static void qtMessageHandler(QtMsgType, const QMessageLogContext&, const QString& msg) {
    logMsg(msg.toUtf8().constData());
}

int main(int argc, char* argv[]) {
    gLog = fopen("mailfs-ui.log", "w");
    qInstallMessageHandler(qtMessageHandler);
    logMsg("=== mailfs-ui starting ===");

    QGuiApplication app(argc, argv);
    app.setOrganizationName("mailfs");
    app.setApplicationName("mailfs-ui");

    logMsg("QGuiApplication created");
    QQuickStyle::setStyle("Material");
    logMsg("Style set to Material");

    TransferManager transferManager;
    ServerManager   serverManager;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("transferManager", &transferManager);
    engine.rootContext()->setContextProperty("serverManager",   &serverManager);

    const QUrl url("qrc:/qt/qml/MailfsUI/qml/main.qml");
    logMsg(("Loading: " + url.toString()).toUtf8().constData());
    engine.load(url);

    if (engine.rootObjects().isEmpty()) {
        logMsg("ERROR: rootObjects empty — QML load failed");
        if (gLog) fclose(gLog);
        return -1;
    }

    logMsg("QML loaded OK, entering event loop");
    int ret = app.exec();
    if (gLog) fclose(gLog);
    return ret;
}
