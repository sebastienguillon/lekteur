#include "AppSettings.h"
#include "MediaScanner.h"
#include "MediaSession.h"
#include "PlayerEngine.h"
#include "PlaylistModel.h"
#include "SingleInstance.h"
#include "SleepInhibitor.h"
#include "WindowController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUrl>
#include <QtTest/QtTest>
#include <clocale>
#include <cmath>
#include <limits>
#include <thread>

namespace {

bool touchFile(const QString &path, const QByteArray &content = "test") {
    const QFileInfo fi(path);
    if (!QDir().mkpath(fi.absolutePath())) {
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    return f.write(content) == content.size();
}

} // namespace

class TestLekteur : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName(QStringLiteral("LekteurTest"));
        QCoreApplication::setOrganizationName(QStringLiteral("sebastienguillon-ctest"));
        QQuickStyle::setStyle(QStringLiteral("Basic"));
        std::setlocale(LC_NUMERIC, "C");
    }

    void testMediaScannerFolderAndNaturalSort() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QVERIFY(touchFile(dir.filePath(QStringLiteral("Track 10.flac"))));
        QVERIFY(touchFile(dir.filePath(QStringLiteral("Track 2.flac"))));
        QVERIFY(touchFile(dir.filePath(QStringLiteral("Track 1.mp3"))));
        QVERIFY(touchFile(dir.filePath(QStringLiteral("nested/clip.mkv"))));
        QVERIFY(touchFile(dir.filePath(QStringLiteral("notes.txt"))));
        QVERIFY(touchFile(dir.filePath(QStringLiteral("movie.srt"))));
        QVERIFY(touchFile(dir.filePath(QStringLiteral(".hidden/secret.mp4"))));
        QVERIFY(touchFile(dir.filePath(QStringLiteral(".dotfile.mp3"))));

        const QStringList found = MediaScanner::expandInputs({dir.path()});
        QCOMPARE(found.size(), 4);

        const QString canonDir = QFileInfo(dir.path()).canonicalFilePath();
        QStringList names;
        for (const QString &p : found) {
            names.push_back(QDir(canonDir).relativeFilePath(p));
        }
        // Natural case-insensitive numeric sort: 'n' < 't', and Track 1 < Track 2 < Track 10.
        QCOMPARE(names, QStringList({
            QStringLiteral("nested/clip.mkv"),
            QStringLiteral("Track 1.mp3"),
            QStringLiteral("Track 2.flac"),
            QStringLiteral("Track 10.flac"),
        }));
    }

    void testMediaScannerM3uRoundTripAndCycleGuard() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString songA = dir.filePath(QStringLiteral("a.flac"));
        const QString songB = dir.filePath(QStringLiteral("sub/b.mp3"));
        QVERIFY(touchFile(songA));
        QVERIFY(touchFile(songB));

        const std::vector<PlaylistItem> items = {
            {songA, QStringLiteral("Alpha Track"), true},
            {songB, QStringLiteral("Beta Track"), false},
            {QStringLiteral("https://stream.example.org/radio.opus"), QStringLiteral("Live Radio"), false},
        };

        const QString m3uPath = dir.filePath(QStringLiteral("mix.m3u8"));
        QVERIFY(MediaScanner::saveM3u8Playlist(m3uPath, items));

        const QStringList reloaded = MediaScanner::expandInputs({m3uPath});
        QCOMPARE(reloaded.size(), 3);
        QCOMPARE(QFileInfo(reloaded[0]).canonicalFilePath(), QFileInfo(songA).canonicalFilePath());
        QCOMPARE(QFileInfo(reloaded[1]).canonicalFilePath(), QFileInfo(songB).canonicalFilePath());
        QCOMPARE(reloaded[2], QStringLiteral("https://stream.example.org/radio.opus"));

        // Circular .m3u8 references must terminate safely without infinite recursion.
        const QString loopA = dir.filePath(QStringLiteral("loop_a.m3u8"));
        const QString loopB = dir.filePath(QStringLiteral("loop_b.m3u8"));
        QVERIFY(touchFile(loopA, "#EXTM3U\nloop_b.m3u8\na.flac\n"));
        QVERIFY(touchFile(loopB, "#EXTM3U\nloop_a.m3u8\nsub/b.mp3\n"));

        const QStringList cycleResult = MediaScanner::expandInputs({loopA});
        QCOMPARE(cycleResult.size(), 2);
    }

    void testPlaylistModelFilterAndCurrentTracking() {
        PlaylistModel model;
        model.setItems({
            {QStringLiteral("/music/01_jazz.flac"), QStringLiteral("Midnight Jazz"), false},
            {QStringLiteral("/music/02_rock.mp3"), QStringLiteral("Desert Rock"), true},
            {QStringLiteral("/music/03_jazz_live.flac"), QStringLiteral("Blue Note Live"), false},
            {QStringLiteral("/video/04_film.mkv"), QStringLiteral("Short Film"), false},
        });

        QCOMPARE(model.totalCount(), 4);
        QCOMPARE(model.rowCount(), 4);
        QVERIFY(!model.isFiltered());

        model.setFilterText(QStringLiteral("jazz"));
        QVERIFY(model.isFiltered());
        QCOMPARE(model.totalCount(), 4);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0), PlaylistModel::SourceIndexRole).toInt(), 0);
        QCOMPARE(model.data(model.index(1), PlaylistModel::SourceIndexRole).toInt(), 2);

        // Changing current index to source 2 updates filtered row 1 cleanly.
        model.setCurrentIndex(2);
        QCOMPARE(model.data(model.index(0), PlaylistModel::IsCurrentRole).toBool(), false);
        QCOMPARE(model.data(model.index(1), PlaylistModel::IsCurrentRole).toBool(), true);

        model.setFilterText(QString{});
        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(model.data(model.index(2), PlaylistModel::IsCurrentRole).toBool(), true);
    }

    void testAppSettingsAndResumeStore() {
        QTemporaryDir mediaDir;
        QVERIFY(mediaDir.isValid());
        const QString moviePath = mediaDir.filePath(QStringLiteral("movie.mkv"));
        QVERIFY(touchFile(moviePath));

        {
            AppSettings s;
            s.setVolume(82.5);
            s.setMuted(true);
            s.setLoopMode(2);
            s.setReplayGainMode(1);
            s.setPlaylistDetached(true);
            s.setHwdecEnabled(false);
            s.setClickVideoToTogglePlay(false);
            s.setPreferredAudioLang(QStringLiteral("eng,en"));
            s.setPreferredSubLang(QStringLiteral("fre,fr"));
            s.setScreenshotDirectory(mediaDir.path());

            // Recent files MRU ordering, deduplication, and cap at 10
            s.clearRecentFiles();
            for (int i = 1; i <= 12; ++i) {
                s.addRecentFile(QStringLiteral("https://example.org/stream_%1.m3u8").arg(i));
            }
            s.addRecentFile(QStringLiteral("https://example.org/stream_5.m3u8"));
            QCOMPARE(s.recentFiles().size(), 10);
            QCOMPARE(s.recentFiles().first(), QStringLiteral("https://example.org/stream_5.m3u8"));
            QCOMPARE(s.displayNameForPath(moviePath), QStringLiteral("movie.mkv"));
            QCOMPARE(s.displayNameForPath(QStringLiteral("https://example.org/live.m3u8")), QStringLiteral("https://example.org/live.m3u8"));

            // Short clip (< 30s) ignored
            s.saveResumePosition(moviePath, 10.0, 20.0);
            QCOMPARE(s.resumePositionFor(moviePath), 0.0);

            // Near start (< 5s) ignored
            s.saveResumePosition(moviePath, 3.0, 600.0);
            QCOMPARE(s.resumePositionFor(moviePath), 0.0);

            // Mid-movie saved
            s.saveResumePosition(moviePath, 185.5, 600.0);
            QCOMPARE(s.resumePositionFor(moviePath), 185.5);
            s.flush();
        }

        // Reload in a fresh AppSettings instance to verify persistence
        {
            AppSettings s2;
            QVERIFY(std::abs(s2.volume() - 82.5) < 0.01);
            QCOMPARE(s2.muted(), true);
            QCOMPARE(s2.loopMode(), 2);
            QCOMPARE(s2.replayGainMode(), 1);
            QCOMPARE(s2.playlistDetached(), true);
            QCOMPARE(s2.hwdecEnabled(), false);
            QCOMPARE(s2.clickVideoToTogglePlay(), false);
            QCOMPARE(s2.preferredAudioLang(), QStringLiteral("eng,en"));
            QCOMPARE(s2.preferredSubLang(), QStringLiteral("fre,fr"));
            QCOMPARE(s2.screenshotDirectory(), mediaDir.path());
            QCOMPARE(s2.recentFiles().size(), 10);
            QCOMPARE(s2.recentFiles().first(), QStringLiteral("https://example.org/stream_5.m3u8"));
            QCOMPARE(s2.resumePositionFor(moviePath), 185.5);

            // Near end clears saved position
            s2.saveResumePosition(moviePath, 590.0, 600.0);
            QCOMPARE(s2.resumePositionFor(moviePath), 0.0);
            s2.clearRecentFiles();
            QCOMPARE(s2.recentFiles().size(), 0);
            s2.setHwdecEnabled(true);
            s2.setClickVideoToTogglePlay(true);
            s2.flush();
        }
    }

    void testSingleInstanceIpcHandoff() {
        const QString uniqueServer = QStringLiteral("lekteur-ctest-%1")
            .arg(QCoreApplication::applicationPid());

        SingleInstance primary(uniqueServer);
        QVERIFY(primary.startListening());
        QVERIFY(primary.isListening());

        QSignalSpy spy(&primary, &SingleInstance::activationRequested);
        const QStringList sent = {
            QStringLiteral("/tmp/video_one.mkv"),
            QStringLiteral("/tmp/audio_two.flac"),
        };

        // Run client connect/send on a separate thread (like a real second process)
        // so the primary server event loop can accept and ACK (required on Windows Named Pipes).
        bool sendOk = false;
        std::thread clientThread([&]() {
            SingleInstance secondary(uniqueServer);
            sendOk = secondary.trySendToRunningInstance(sent, true, 2000);
        });

        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 3000);
        clientThread.join();
        QVERIFY(sendOk);
        const QList<QVariant> args = spy.takeFirst();
        QCOMPARE(args.at(0).toStringList(), sent);
        QCOMPARE(args.at(1).toBool(), true);
    }

    void testPlayerEngineAndMediaSessionLifecycle() {
        AppSettings settings;
        settings.setLoopMode(0);
        settings.setReplayGainMode(0);

        PlayerEngine engine(&settings);
        MediaSession session(&engine);

        QCOMPARE(engine.formatTime(0.0), QStringLiteral("00:00"));
        QCOMPARE(engine.formatTime(65.9), QStringLiteral("01:05"));
        QCOMPARE(engine.formatTime(3661.0), QStringLiteral("1:01:01"));
        QCOMPARE(engine.formatTime(-5.0), QStringLiteral("00:00"));
        QCOMPARE(engine.formatTime(std::numeric_limits<double>::quiet_NaN()), QStringLiteral("00:00"));

        QVERIFY(engine.isSubtitleUrl(QUrl::fromLocalFile(QStringLiteral("/tmp/movie.srt"))));
        QVERIFY(engine.isSubtitleUrl(QUrl::fromLocalFile(QStringLiteral("/tmp/anime.ASS"))));
        QVERIFY(!engine.isSubtitleUrl(QUrl::fromLocalFile(QStringLiteral("/tmp/movie.mkv"))));

        QCOMPARE(engine.sleepInhibited(), false);
        QCOMPARE(engine.loopMode(), static_cast<int>(PlayerEngine::LoopOff));
        engine.cycleLoopMode();
        QCOMPARE(engine.loopMode(), static_cast<int>(PlayerEngine::LoopTrack));
        engine.cycleLoopMode();
        QCOMPARE(engine.loopMode(), static_cast<int>(PlayerEngine::LoopPlaylist));

        QCOMPARE(engine.replayGainMode(), static_cast<int>(PlayerEngine::ReplayGainOff));
        engine.cycleReplayGainMode();
        QCOMPARE(engine.replayGainMode(), static_cast<int>(PlayerEngine::ReplayGainTrack));

        // Phase 4 video transforms & subtitle scale
        QCOMPARE(engine.aspectRatio(), QStringLiteral("auto"));
        engine.cycleAspectRatio();
        QCOMPARE(engine.aspectRatio(), QStringLiteral("16:9"));
        engine.setAspectRatio(QStringLiteral("auto"));
        QCOMPARE(engine.aspectRatio(), QStringLiteral("auto"));

        QCOMPARE(engine.videoRotate(), 0);
        engine.rotateVideo(90);
        QCOMPARE(engine.videoRotate(), 90);
        engine.rotateVideo(270);
        QCOMPARE(engine.videoRotate(), 0);

        engine.adjustSubScale(0.2);
        QVERIFY(std::abs(engine.subScale() - 1.2) < 0.01);
        engine.resetSubScale();
        QVERIFY(std::abs(engine.subScale() - 1.0) < 0.01);

        session.syncNowPlaying();
    }

    void testWindowControllerDwmFullscreenRect() {
        QRect out;

        // Single monitor: extends bottom edge by 1px.
        const QRect single(0, 0, 2560, 1440);
        QVERIFY(WindowController::adjustFullscreenRectForDwm(single, {single}, out));
        QCOMPARE(out, QRect(0, 0, 2560, 1441));

        // Three horizontal monitors: bottom edge is free on every monitor.
        const QList<QRect> tripleHoriz = {
            QRect(-2560, 0, 2560, 1440),
            QRect(0, 0, 2560, 1440),
            QRect(2560, 0, 2560, 1440),
        };
        QVERIFY(WindowController::adjustFullscreenRectForDwm(tripleHoriz[2], tripleHoriz, out));
        QCOMPARE(out, QRect(2560, 0, 2560, 1441));

        // Vertically stacked monitors: top monitor extends upward so it never bleeds into bottom monitor.
        const QList<QRect> vertical = {
            QRect(0, 0, 1920, 1080),
            QRect(0, 1080, 1920, 1080),
        };
        QVERIFY(WindowController::adjustFullscreenRectForDwm(vertical[0], vertical, out));
        QCOMPARE(out, QRect(0, -1, 1920, 1081));
        QVERIFY(WindowController::adjustFullscreenRectForDwm(vertical[1], vertical, out));
        QCOMPARE(out, QRect(0, 1080, 1920, 1081));

        // Top and bottom blocked: extends right edge by 1px.
        const QRect center(0, 0, 1920, 1080);
        const QList<QRect> topBottomBlocked = {
            center,
            QRect(0, -1080, 1920, 1080),
            QRect(0, 1080, 1920, 1080),
        };
        QVERIFY(WindowController::adjustFullscreenRectForDwm(center, topBottomBlocked, out));
        QCOMPARE(out, QRect(0, 0, 1921, 1080));

        // Top, bottom, and right blocked: extends left edge by 1px.
        QList<QRect> threeBlocked = topBottomBlocked;
        threeBlocked.push_back(QRect(1920, 0, 1920, 1080));
        QVERIFY(WindowController::adjustFullscreenRectForDwm(center, threeBlocked, out));
        QCOMPARE(out, QRect(-1, 0, 1921, 1080));

        // All four edges bordered by neighbors: returns false so caller falls back to WS_BORDER.
        QList<QRect> allBlocked = threeBlocked;
        allBlocked.push_back(QRect(-1920, 0, 1920, 1080));
        QVERIFY(!WindowController::adjustFullscreenRectForDwm(center, allBlocked, out));
        QCOMPARE(out, center);
    }

    void testQmlComponentsCompileCleanly() {
        QQmlEngine engine;
        const QStringList components = {
            QStringLiteral("Main"),
            QStringLiteral("ControlBar"),
            QStringLiteral("PlayerIcon"),
            QStringLiteral("VideoContextMenu"),
            QStringLiteral("PreferencesDialog"),
            QStringLiteral("PlaylistPanel"),
            QStringLiteral("AudioView"),
            QStringLiteral("OpenUrlDialog"),
            QStringLiteral("ShortcutsOverlay"),
            QStringLiteral("TrackMenu"),
            QStringLiteral("OsdOverlay"),
        };
        for (const QString &name : components) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
            QQmlComponent comp(&engine, QStringLiteral("Lekteur"), name);
#else
            QQmlComponent comp(&engine, QUrl(QStringLiteral("qrc:/Lekteur/%1.qml").arg(name)));
#endif
            QVERIFY2(
                comp.status() == QQmlComponent::Ready,
                qPrintable(QStringLiteral("%1 failed to compile: %2").arg(name, comp.errorString())));
        }
    }
};

QTEST_MAIN(TestLekteur)
#include "test_lekteur.moc"
