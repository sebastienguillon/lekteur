#include "AppSettings.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QScreen>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr int kMaxResumeEntries = 500;
constexpr int kMaxRecentFiles = 10;
constexpr double kMinResumeDurationSec = 30.0;
constexpr double kMinResumePosSec = 5.0;
constexpr double kMinRemainingSec = 15.0;
} // namespace

QString AppSettings::appVersion() const {
    return QStringLiteral(LEKTEUR_VERSION_STRING);
}

AppSettings::AppSettings(QObject *parent)
    : QObject(parent) {
    volume_ = std::clamp(settings_.value(QStringLiteral("playback/volume"), 100.0).toDouble(), 0.0, 130.0);
    muted_ = settings_.value(QStringLiteral("playback/muted"), false).toBool();
    loopMode_ = std::clamp(settings_.value(QStringLiteral("playback/loopMode"), 0).toInt(), 0, 2);
    replayGainMode_ = std::clamp(settings_.value(QStringLiteral("playback/replayGainMode"), 0).toInt(), 0, 2);
    playlistOpen_ = settings_.value(QStringLiteral("ui/playlistOpen"), false).toBool();
    playlistDetached_ = settings_.value(QStringLiteral("ui/playlistDetached"), false).toBool();
    resumeEnabled_ = settings_.value(QStringLiteral("playback/resumeEnabled"), true).toBool();
    hwdecEnabled_ = settings_.value(QStringLiteral("playback/hwdecEnabled"), true).toBool();
    clickVideoToTogglePlay_ = settings_.value(QStringLiteral("playback/clickVideoToTogglePlay"), true).toBool();
    preferredAudioLang_ = settings_.value(QStringLiteral("playback/preferredAudioLang"), QString{}).toString().trimmed();
    preferredSubLang_ = settings_.value(QStringLiteral("playback/preferredSubLang"), QString{}).toString().trimmed();

    QString defaultScreenshots = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (defaultScreenshots.isEmpty()) {
        defaultScreenshots = QDir::homePath();
    }
    screenshotDirectory_ = settings_.value(QStringLiteral("playback/screenshotDirectory"), defaultScreenshots).toString();
    recentFiles_ = settings_.value(QStringLiteral("ui/recentFiles")).toStringList();
    if (recentFiles_.size() > kMaxRecentFiles) {
        recentFiles_ = recentFiles_.mid(0, kMaxRecentFiles);
    }

    windowWidth_ = std::clamp(settings_.value(QStringLiteral("window/width"), 1120).toInt(), 640, 7680);
    windowHeight_ = std::clamp(settings_.value(QStringLiteral("window/height"), 680).toInt(), 420, 4320);

    if (settings_.contains(QStringLiteral("window/x")) && settings_.contains(QStringLiteral("window/y"))) {
        const int savedX = settings_.value(QStringLiteral("window/x")).toInt();
        const int savedY = settings_.value(QStringLiteral("window/y")).toInt();
        const QRect savedRect(savedX, savedY, windowWidth_, windowHeight_);

        // Only restore coordinates if at least part of the window intersects a connected screen.
        const auto screens = QGuiApplication::screens();
        for (const QScreen *screen : screens) {
            if (screen && screen->availableGeometry().intersects(savedRect)) {
                windowX_ = savedX;
                windowY_ = savedY;
                hasSavedWindowPos_ = true;
                break;
            }
        }
    }

    loadResumeStore();
}

AppSettings::~AppSettings() {
    flush();
}

void AppSettings::setVolume(double v) {
    const double clamped = std::clamp(v, 0.0, 130.0);
    if (std::abs(volume_ - clamped) < 0.01) {
        return;
    }
    volume_ = clamped;
    settings_.setValue(QStringLiteral("playback/volume"), volume_);
    emit volumeChanged();
}

void AppSettings::setMuted(bool m) {
    if (muted_ == m) {
        return;
    }
    muted_ = m;
    settings_.setValue(QStringLiteral("playback/muted"), muted_);
    emit mutedChanged();
}

void AppSettings::setLoopMode(int mode) {
    const int clamped = std::clamp(mode, 0, 2);
    if (loopMode_ == clamped) {
        return;
    }
    loopMode_ = clamped;
    settings_.setValue(QStringLiteral("playback/loopMode"), loopMode_);
    emit loopModeChanged();
}

void AppSettings::setReplayGainMode(int mode) {
    const int clamped = std::clamp(mode, 0, 2);
    if (replayGainMode_ == clamped) {
        return;
    }
    replayGainMode_ = clamped;
    settings_.setValue(QStringLiteral("playback/replayGainMode"), replayGainMode_);
    emit replayGainModeChanged();
}

void AppSettings::setPlaylistOpen(bool open) {
    if (playlistOpen_ == open) {
        return;
    }
    playlistOpen_ = open;
    settings_.setValue(QStringLiteral("ui/playlistOpen"), playlistOpen_);
    emit playlistOpenChanged();
}

void AppSettings::setPlaylistDetached(bool detached) {
    if (playlistDetached_ == detached) {
        return;
    }
    playlistDetached_ = detached;
    settings_.setValue(QStringLiteral("ui/playlistDetached"), playlistDetached_);
    emit playlistDetachedChanged();
}

void AppSettings::setResumeEnabled(bool enabled) {
    if (resumeEnabled_ == enabled) {
        return;
    }
    resumeEnabled_ = enabled;
    settings_.setValue(QStringLiteral("playback/resumeEnabled"), resumeEnabled_);
    emit resumeEnabledChanged();
}

void AppSettings::setHwdecEnabled(bool enabled) {
    if (hwdecEnabled_ == enabled) {
        return;
    }
    hwdecEnabled_ = enabled;
    settings_.setValue(QStringLiteral("playback/hwdecEnabled"), hwdecEnabled_);
    emit hwdecEnabledChanged();
}

void AppSettings::setClickVideoToTogglePlay(bool enabled) {
    if (clickVideoToTogglePlay_ == enabled) {
        return;
    }
    clickVideoToTogglePlay_ = enabled;
    settings_.setValue(QStringLiteral("playback/clickVideoToTogglePlay"), clickVideoToTogglePlay_);
    emit clickVideoToTogglePlayChanged();
}

void AppSettings::setPreferredAudioLang(const QString &langs) {
    const QString clean = langs.trimmed();
    if (preferredAudioLang_ == clean) {
        return;
    }
    preferredAudioLang_ = clean;
    settings_.setValue(QStringLiteral("playback/preferredAudioLang"), preferredAudioLang_);
    emit preferredAudioLangChanged();
}

void AppSettings::setPreferredSubLang(const QString &langs) {
    const QString clean = langs.trimmed();
    if (preferredSubLang_ == clean) {
        return;
    }
    preferredSubLang_ = clean;
    settings_.setValue(QStringLiteral("playback/preferredSubLang"), preferredSubLang_);
    emit preferredSubLangChanged();
}

void AppSettings::setScreenshotDirectory(const QString &dir) {
    const QString clean = dir.trimmed();
    if (clean.isEmpty() || screenshotDirectory_ == clean) {
        return;
    }
    screenshotDirectory_ = clean;
    settings_.setValue(QStringLiteral("playback/screenshotDirectory"), screenshotDirectory_);
    emit screenshotDirectoryChanged();
}

void AppSettings::setScreenshotDirectoryFromUrl(const QUrl &url) {
    const QString local = url.isLocalFile() ? url.toLocalFile() : url.toString();
    setScreenshotDirectory(local);
}

void AppSettings::addRecentFile(const QString &path) {
    const QString clean = path.trimmed();
    if (clean.isEmpty()) {
        return;
    }
    const QString normalized = clean.contains(QStringLiteral("://"))
        ? clean
        : canonicalKey(clean);
    if (normalized.isEmpty()) {
        return;
    }
    recentFiles_.removeAll(normalized);
    recentFiles_.prepend(normalized);
    while (recentFiles_.size() > kMaxRecentFiles) {
        recentFiles_.removeLast();
    }
    settings_.setValue(QStringLiteral("ui/recentFiles"), recentFiles_);
    emit recentFilesChanged();
}

void AppSettings::clearRecentFiles() {
    if (recentFiles_.isEmpty()) {
        return;
    }
    recentFiles_.clear();
    settings_.setValue(QStringLiteral("ui/recentFiles"), recentFiles_);
    emit recentFilesChanged();
}

void AppSettings::clearResumeHistory() {
    if (!resumeEntries_.isEmpty()) {
        resumeEntries_.clear();
        resumeDirty_ = true;
    }
    flush();
}

QString AppSettings::displayNameForPath(const QString &path) const {
    if (path.contains(QStringLiteral("://"))) {
        return path;
    }
    const QString name = QFileInfo(path).fileName();
    return name.isEmpty() ? path : name;
}

void AppSettings::saveWindowGeometry(int x, int y, int width, int height) {
    if (width < 640 || height < 420) {
        return;
    }
    windowX_ = x;
    windowY_ = y;
    windowWidth_ = width;
    windowHeight_ = height;
    hasSavedWindowPos_ = true;

    settings_.setValue(QStringLiteral("window/x"), windowX_);
    settings_.setValue(QStringLiteral("window/y"), windowY_);
    settings_.setValue(QStringLiteral("window/width"), windowWidth_);
    settings_.setValue(QStringLiteral("window/height"), windowHeight_);
    emit windowGeometryChanged();
}

QString AppSettings::resumeFilePath() const {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(dataDir).filePath(QStringLiteral("resume.json"));
}

QString AppSettings::canonicalKey(const QString &path) const {
    if (path.isEmpty()) {
        return {};
    }
    const QFileInfo fi(path);
    if (fi.exists()) {
        const QString canon = fi.canonicalFilePath();
        return canon.isEmpty() ? fi.absoluteFilePath() : canon;
    }
    return path;
}

double AppSettings::resumePositionFor(const QString &path) const {
    if (!resumeEnabled_) {
        return 0.0;
    }
    const QString key = canonicalKey(path);
    const auto it = resumeEntries_.constFind(key);
    if (it == resumeEntries_.constEnd()) {
        return 0.0;
    }
    return it->position;
}

void AppSettings::saveResumePosition(const QString &path, double position, double duration) {
    if (!resumeEnabled_ || path.isEmpty() || !std::isfinite(position) || !std::isfinite(duration)) {
        return;
    }
    if (duration < kMinResumeDurationSec) {
        return;
    }
    const QString key = canonicalKey(path);
    if (key.isEmpty()) {
        return;
    }

    // Clear if near start or near end so finished files replay from the beginning.
    const double ratio = position / duration;
    if (position < kMinResumePosSec || (duration - position) < kMinRemainingSec || ratio > 0.96) {
        clearResumePosition(key);
        return;
    }

    resumeEntries_[key] = ResumeEntry{
        .position = position,
        .updatedAt = QDateTime::currentSecsSinceEpoch(),
    };
    resumeDirty_ = true;
}

void AppSettings::clearResumePosition(const QString &path) {
    const QString key = canonicalKey(path);
    if (resumeEntries_.remove(key) > 0) {
        resumeDirty_ = true;
    }
}

void AppSettings::flush() {
    if (resumeDirty_) {
        saveResumeStore();
    }
    settings_.sync();
}

void AppSettings::loadResumeStore() {
    QFile file(resumeFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        if (!it.value().isObject()) {
            continue;
        }
        const QJsonObject entry = it.value().toObject();
        const double pos = entry.value(QStringLiteral("pos")).toDouble(0.0);
        const qint64 ts = static_cast<qint64>(entry.value(QStringLiteral("ts")).toDouble(0.0));
        if (pos > 0.0) {
            resumeEntries_.insert(it.key(), ResumeEntry{pos, ts});
        }
    }
}

void AppSettings::saveResumeStore() {
    const QString targetPath = resumeFilePath();
    const QFileInfo fi(targetPath);
    QDir().mkpath(fi.absolutePath());

    // Trim oldest entries if store exceeds cap.
    if (resumeEntries_.size() > kMaxResumeEntries) {
        std::vector<std::pair<QString, qint64>> order;
        order.reserve(static_cast<std::size_t>(resumeEntries_.size()));
        for (auto it = resumeEntries_.constBegin(); it != resumeEntries_.constEnd(); ++it) {
            order.emplace_back(it.key(), it->updatedAt);
        }
        std::sort(order.begin(), order.end(), [](const auto &a, const auto &b) {
            return a.second > b.second;
        });
        for (std::size_t i = static_cast<std::size_t>(kMaxResumeEntries); i < order.size(); ++i) {
            resumeEntries_.remove(order[i].first);
        }
    }

    QJsonObject root;
    for (auto it = resumeEntries_.constBegin(); it != resumeEntries_.constEnd(); ++it) {
        QJsonObject entry;
        entry.insert(QStringLiteral("pos"), it->position);
        entry.insert(QStringLiteral("ts"), static_cast<double>(it->updatedAt));
        root.insert(it.key(), entry);
    }

    // QSaveFile writes atomically via temp file + rename so crashes never corrupt resume.json.
    QSaveFile out(targetPath);
    if (out.open(QIODevice::WriteOnly)) {
        out.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
        if (out.commit()) {
            resumeDirty_ = false;
        }
    }
}
