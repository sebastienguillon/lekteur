#include "AppSettings.h"
#include "MediaSession.h"
#include "PlayerEngine.h"
#include "SingleInstance.h"
#include "WindowController.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QEvent>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <QUrl>
#include <QVariantMap>
#include <clocale>
#include <functional>

namespace {

QStringList resolveInputArgs(const QStringList &rawArgs) {
    QStringList resolved;
    resolved.reserve(rawArgs.size());
    for (const QString &arg : rawArgs) {
        const QFileInfo fi(arg);
        resolved.push_back(fi.exists() ? fi.absoluteFilePath() : arg);
    }
    return resolved;
}

void routeIncomingPaths(PlayerEngine &engine, const QStringList &paths, bool append) {
    if (paths.isEmpty()) {
        return;
    }
    QList<QUrl> urls;
    urls.reserve(paths.size());
    bool allSubtitles = true;
    for (const QString &p : paths) {
        const QUrl url = p.contains(QStringLiteral("://")) ? QUrl(p) : QUrl::fromLocalFile(p);
        urls.push_back(url);
        if (!engine.isSubtitleUrl(url)) {
            allSubtitles = false;
        }
    }
    if (allSubtitles && engine.hasMedia()) {
        engine.addSubtitleUrls(urls);
    } else if (append) {
        engine.appendUrls(urls);
    } else {
        engine.openUrls(urls);
    }
}

// Captures macOS Finder "Open With…" / Dock-drop QFileOpenEvent, including
// events delivered before QML finishes loading.
class FileOpenEventFilter : public QObject {
public:
    explicit FileOpenEventFilter(std::function<void(const QUrl &)> handler, QObject *parent = nullptr)
        : QObject(parent),
          handler_(std::move(handler)) {}

    bool eventFilter(QObject *watched, QEvent *event) override {
        if (event->type() == QEvent::FileOpen) {
            const auto *openEvent = static_cast<QFileOpenEvent *>(event);
            const QUrl url = openEvent->url().isValid()
                ? openEvent->url()
                : QUrl::fromLocalFile(openEvent->file());
            if (url.isValid() && !url.isEmpty() && handler_) {
                handler_(url);
                return true;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    std::function<void(const QUrl &)> handler_;
};

} // namespace

int main(int argc, char *argv[]) {
    // Qt Quick must use OpenGL so libmpv's OpenGL Render API can render directly
    // into Qt's scene graph for tear-free translucent overlays.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

#ifdef Q_OS_MACOS
    // macOS defaults to legacy OpenGL 2.1 unless a 4.1 Core Profile is requested.
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setVersion(4, 1);
    format.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(format);
#endif

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Lekteur"));
    app.setOrganizationName(QStringLiteral("sebastienguillon"));
    app.setOrganizationDomain(QStringLiteral("github.com/sebastienguillon"));
    app.setApplicationVersion(QStringLiteral(LEKTEUR_VERSION_STRING));

    // libmpv requires C numeric locale (must be set after QGuiApplication init).
    std::setlocale(LC_NUMERIC, "C");

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Lekteur — fast cross-platform media player"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption newWindowOpt(
        QStringLiteral("new-window"),
        QStringLiteral("Launch an independent window instead of handing off to the running instance."));
    const QCommandLineOption appendOpt(
        QStringLiteral("append"),
        QStringLiteral("Append files to the current playlist instead of replacing it."));
    parser.addOption(newWindowOpt);
    parser.addOption(appendOpt);
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Media files, folders, playlists, or URLs to open."), QStringLiteral("[files...]"));
    parser.process(app);

    const QStringList initialPaths = resolveInputArgs(parser.positionalArguments());
    const bool appendMode = parser.isSet(appendOpt);
    const bool forceNewWindow = parser.isSet(newWindowOpt);

    SingleInstance singleInstance;
    if (!forceNewWindow) {
        if (singleInstance.trySendToRunningInstance(initialPaths, appendMode)) {
            return 0;
        }
        singleInstance.startListening();
    }

    // Destruction order matters (reverse of declaration):
    // 1. fileOpenFilter destroyed FIRST -> detaches from app
    // 2. mediaSession destroyed SECOND -> unregisters OS media keys / Now Playing before QML/engine die
    // 3. qmlEngine destroyed THIRD -> tears down window & OpenGL mpv_render_context
    // 4. playerEngine destroyed FOURTH -> flushes resume pos to appSettings & destroys mpv_handle
    // 5. appSettings destroyed FIFTH -> syncs QSettings & resume.json cleanly
    AppSettings appSettings;
    PlayerEngine playerEngine(&appSettings);
    WindowController windowController;
    QQmlApplicationEngine qmlEngine;

    auto raiseMainWindow = [&qmlEngine, &windowController]() {
        if (auto *win = qobject_cast<QQuickWindow *>(qmlEngine.rootObjects().value(0))) {
            if (win->windowState() & Qt::WindowMinimized) {
                windowController.restoreFromMinimized(win);
            }
            win->show();
            win->raise();
            win->requestActivate();
        }
    };

    MediaSession mediaSession(
        &playerEngine,
        raiseMainWindow,
        []() { QCoreApplication::quit(); });

    QObject::connect(
        &singleInstance,
        &SingleInstance::activationRequested,
        &playerEngine,
        [&](const QStringList &paths, bool append) {
            routeIncomingPaths(playerEngine, paths, append);
            raiseMainWindow();
        });

    FileOpenEventFilter fileOpenFilter([&](const QUrl &url) {
        const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
        routeIncomingPaths(playerEngine, {path}, false);
        raiseMainWindow();
    });
    app.installEventFilter(&fileOpenFilter);

    qmlEngine.setInitialProperties({
        {QStringLiteral("player"), QVariant::fromValue(&playerEngine)},
        {QStringLiteral("appSettings"), QVariant::fromValue(&appSettings)},
        {QStringLiteral("windowController"), QVariant::fromValue(&windowController)},
    });

    QObject::connect(
        &qmlEngine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(EXIT_FAILURE); },
        Qt::QueuedConnection);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    qmlEngine.loadFromModule(QStringLiteral("Lekteur"), QStringLiteral("Main"));
#else
    qmlEngine.load(QUrl(QStringLiteral("qrc:/Lekteur/Main.qml")));
#endif

    if (!initialPaths.isEmpty()) {
        routeIncomingPaths(playerEngine, initialPaths, appendMode);
    }

    return app.exec();
}
