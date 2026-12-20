#include "AppSettings.h"
#include "PlayerEngine.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <QVariantMap>
#include <clocale>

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
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Media files or URLs to open."), QStringLiteral("[files...]"));
    parser.process(app);

    // Destruction order matters:
    // 1. qmlEngine destroyed FIRST -> tears down window & OpenGL mpv_render_context
    // 2. playerEngine destroyed SECOND -> flushes resume pos to appSettings & destroys mpv_handle
    // 3. appSettings destroyed LAST -> syncs QSettings & resume.json cleanly
    AppSettings appSettings;
    PlayerEngine playerEngine(&appSettings);

    QQmlApplicationEngine qmlEngine;
    qmlEngine.setInitialProperties({
        {QStringLiteral("player"), QVariant::fromValue(&playerEngine)},
        {QStringLiteral("appSettings"), QVariant::fromValue(&appSettings)},
    });

    QObject::connect(
        &qmlEngine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(EXIT_FAILURE); },
        Qt::QueuedConnection);

    qmlEngine.loadFromModule(QStringLiteral("Lekteur"), QStringLiteral("Main"));

    if (!parser.positionalArguments().isEmpty()) {
        QStringList resolved;
        resolved.reserve(parser.positionalArguments().size());
        for (const QString &arg : parser.positionalArguments()) {
            const QFileInfo fi(arg);
            resolved.push_back(fi.exists() ? fi.absoluteFilePath() : arg);
        }
        playerEngine.openLocalPaths(resolved);
    }

    return app.exec();
}
