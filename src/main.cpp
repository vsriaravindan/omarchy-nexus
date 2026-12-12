// Nexus — a futuristic control center for the Omarchy desktop.

#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QProcess>
#include <QDir>
#include <QLockFile>
#include <QStandardPaths>
#include <QThread>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QImage>
#include <QDir>
#include <QFileInfo>
#include <QTimer>
#include <QUrl>
#include <QWindow>

#include <cstring>
#include <unistd.h>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {
QString socketName() {
    return QStringLiteral("nexus-%1").arg(QString::number(getuid()));
}

// Wayland activation tokens do not survive a launcher->process hop, so ask
// Hyprland to focus the existing Nexus window after a second launch.
void focusExistingNexus() {
    const QString helper = QStandardPaths::findExecutable("omarchy-hyprland-focus-app");
    if (!helper.isEmpty())
        QProcess::startDetached(helper, {"nexus"});
}
}

int main(int argc, char *argv[]) {
    QString screenshotPath;
    int startSection = 0;
    int screenshotDelay = 3400;
    QString startOverlay;
    for (int index = 1; index < argc; ++index) {
        if (std::strcmp(argv[index], "--version") == 0) {
            std::printf("nexus 1.2.0\n");
            return 0;
        }
        if (std::strcmp(argv[index], "--demo") == 0)
            qputenv("NEXUS_DEMO", "1");
        if (std::strcmp(argv[index], "--screenshot") == 0 && index + 1 < argc)
            screenshotPath = QString::fromLocal8Bit(argv[++index]);
        if (std::strcmp(argv[index], "--section") == 0 && index + 1 < argc)
            startSection = QByteArray(argv[++index]).toInt();
        if (std::strcmp(argv[index], "--preview") == 0 && index + 1 < argc)
            startOverlay = QString::fromLocal8Bit(argv[++index]);
        if (std::strcmp(argv[index], "--shot-delay") == 0 && index + 1 < argc)
            screenshotDelay = QByteArray(argv[++index]).toInt();
    }
    // Documentation images are rendered without touching the live desktop.
    if (!screenshotPath.isEmpty()) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
        qputenv("QT_QUICK_BACKEND", "software");
        qputenv("QT_FORCE_STDERR_LOGGING", "1");
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("nexus");
    app.setApplicationDisplayName("Nexus");
    app.setApplicationVersion("1.2.0");
    app.setOrganizationName("Omarchy");

    // Matches the window to nexus.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("nexus");
    app.setWindowIcon(QIcon::fromTheme("nexus"));

    const QString name = socketName();
    QString runtimeDirectory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtimeDirectory.isEmpty())
        runtimeDirectory = QDir::tempPath();
    QLockFile instanceGuard(runtimeDirectory + "/nexus.lock");
    if (screenshotPath.isEmpty() && !instanceGuard.tryLock(100)) {
        // Another Nexus already owns the lock. Wake it through the local socket
        // and leave; never create a second window.
        QLocalSocket socket;
        for (int attempt = 0; attempt < 15; ++attempt) {
            socket.connectToServer(name);
            if (socket.waitForConnected(120))
                break;
            QThread::msleep(60);
        }
        if (socket.state() == QLocalSocket::ConnectedState) {
            socket.write("show\n");
            socket.waitForBytesWritten(250);
            socket.disconnectFromServer();
        } else {
            std::fprintf(stderr, "nexus: another instance is running\n");
        }
        focusExistingNexus();
        return 0;
    }

    QQuickStyle::setStyle("Material");

    // The HUD is monospace by design; fall back to the system monospace when
    // the Nerd Font hasn't been installed yet.
    const auto families = QFontDatabase::families();
    QFont font(families.contains("JetBrainsMono Nerd Font") ? "JetBrainsMono Nerd Font"
                                                            : "monospace");
    font.setPixelSize(12);
    app.setFont(font);

    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    QObject::connect(&translator, &Translator::changed, &backend, &Backend::refresh);

    // A theme switch is followed by a shell restart; wait a beat before probing
    // again so the new symlinks are in place.
    QTimer themeRefresh;
    themeRefresh.setSingleShot(true);
    themeRefresh.setInterval(600);
    QObject::connect(&theme, &Theme::changed, &themeRefresh, [&themeRefresh] { themeRefresh.start(); });
    QObject::connect(&themeRefresh, &QTimer::timeout, &backend, &Backend::refresh);

    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("startSection", startSection);
    engine.rootContext()->setContextProperty("startOverlay", startOverlay);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(screenshotDelay, &app, [&engine, screenshotPath] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) {
                const QImage image = window->grabWindow();
                const QString absolute = QFileInfo(screenshotPath).absoluteFilePath();
                QDir().mkpath(QFileInfo(absolute).absolutePath());
                if (!image.save(absolute))
                    std::fprintf(stderr, "nexus: could not save screenshot to %s\n", qPrintable(absolute));
                else
                    std::fprintf(stderr, "nexus: wrote %s\n", qPrintable(absolute));
            }
            QCoreApplication::quit();
        });
        return app.exec();
    }

    // The lock above is the single-instance truth; this socket carries the
    // "show" request from a later launch to the running window.
    QLocalServer::removeServer(name);
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (server.listen(name)) {
        QObject::connect(&server, &QLocalServer::newConnection, &app, [&engine, &server] {
            while (server.hasPendingConnections()) {
                QLocalSocket *connection = server.nextPendingConnection();
                connection->deleteLater();
                if (auto *window = qobject_cast<QWindow *>(engine.rootObjects().value(0))) {
                    window->show();
                    window->raise();
                    window->requestActivate();
                }
                focusExistingNexus();
            }
        });
    } else {
        std::fprintf(stderr, "nexus: could not open the instance socket\n");
    }

    return app.exec();
}
