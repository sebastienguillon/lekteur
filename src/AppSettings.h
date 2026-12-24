#pragma once

#include <QHash>
#include <QObject>
#include <QRect>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtQml/qqmlregistration.h>
#include <cstdint>

class AppSettings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by application entry point")

    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(int loopMode READ loopMode WRITE setLoopMode NOTIFY loopModeChanged)
    Q_PROPERTY(int replayGainMode READ replayGainMode WRITE setReplayGainMode NOTIFY replayGainModeChanged)
    Q_PROPERTY(bool playlistOpen READ playlistOpen WRITE setPlaylistOpen NOTIFY playlistOpenChanged)
    Q_PROPERTY(bool playlistDetached READ playlistDetached WRITE setPlaylistDetached NOTIFY playlistDetachedChanged)
    Q_PROPERTY(bool resumeEnabled READ resumeEnabled WRITE setResumeEnabled NOTIFY resumeEnabledChanged)
    Q_PROPERTY(bool hwdecEnabled READ hwdecEnabled WRITE setHwdecEnabled NOTIFY hwdecEnabledChanged)
    Q_PROPERTY(bool clickVideoToTogglePlay READ clickVideoToTogglePlay WRITE setClickVideoToTogglePlay NOTIFY clickVideoToTogglePlayChanged)
    Q_PROPERTY(QString preferredAudioLang READ preferredAudioLang WRITE setPreferredAudioLang NOTIFY preferredAudioLangChanged)
    Q_PROPERTY(QString preferredSubLang READ preferredSubLang WRITE setPreferredSubLang NOTIFY preferredSubLangChanged)
    Q_PROPERTY(QString screenshotDirectory READ screenshotDirectory WRITE setScreenshotDirectory NOTIFY screenshotDirectoryChanged)
    Q_PROPERTY(QStringList recentFiles READ recentFiles NOTIFY recentFilesChanged)
    Q_PROPERTY(int windowWidth READ windowWidth NOTIFY windowGeometryChanged)
    Q_PROPERTY(int windowHeight READ windowHeight NOTIFY windowGeometryChanged)
    Q_PROPERTY(int windowX READ windowX NOTIFY windowGeometryChanged)
    Q_PROPERTY(int windowY READ windowY NOTIFY windowGeometryChanged)
    Q_PROPERTY(bool hasSavedWindowPos READ hasSavedWindowPos NOTIFY windowGeometryChanged)

public:
    explicit AppSettings(QObject *parent = nullptr);
    ~AppSettings() override;

    QString appVersion() const;

    double volume() const { return volume_; }
    void setVolume(double v);

    bool muted() const { return muted_; }
    void setMuted(bool m);

    int loopMode() const { return loopMode_; }
    void setLoopMode(int mode);

    int replayGainMode() const { return replayGainMode_; }
    void setReplayGainMode(int mode);

    bool playlistOpen() const { return playlistOpen_; }
    void setPlaylistOpen(bool open);

    bool playlistDetached() const { return playlistDetached_; }
    void setPlaylistDetached(bool detached);

    bool resumeEnabled() const { return resumeEnabled_; }
    void setResumeEnabled(bool enabled);

    bool hwdecEnabled() const { return hwdecEnabled_; }
    void setHwdecEnabled(bool enabled);

    bool clickVideoToTogglePlay() const { return clickVideoToTogglePlay_; }
    void setClickVideoToTogglePlay(bool enabled);

    QString preferredAudioLang() const { return preferredAudioLang_; }
    void setPreferredAudioLang(const QString &langs);

    QString preferredSubLang() const { return preferredSubLang_; }
    void setPreferredSubLang(const QString &langs);

    QString screenshotDirectory() const { return screenshotDirectory_; }
    void setScreenshotDirectory(const QString &dir);
    Q_INVOKABLE void setScreenshotDirectoryFromUrl(const QUrl &url);

    QStringList recentFiles() const { return recentFiles_; }
    Q_INVOKABLE void addRecentFile(const QString &path);
    Q_INVOKABLE void clearRecentFiles();
    Q_INVOKABLE void clearResumeHistory();
    Q_INVOKABLE QString displayNameForPath(const QString &path) const;

    int windowWidth() const { return windowWidth_; }
    int windowHeight() const { return windowHeight_; }
    int windowX() const { return windowX_; }
    int windowY() const { return windowY_; }
    bool hasSavedWindowPos() const { return hasSavedWindowPos_; }

    Q_INVOKABLE void saveWindowGeometry(int x, int y, int width, int height);

    // Per-file resume position persistence (LRU-bounded JSON store in AppDataLocation).
    double resumePositionFor(const QString &path) const;
    void saveResumePosition(const QString &path, double position, double duration);
    void clearResumePosition(const QString &path);
    void flush();

signals:
    void volumeChanged();
    void mutedChanged();
    void loopModeChanged();
    void replayGainModeChanged();
    void playlistOpenChanged();
    void playlistDetachedChanged();
    void resumeEnabledChanged();
    void hwdecEnabledChanged();
    void clickVideoToTogglePlayChanged();
    void preferredAudioLangChanged();
    void preferredSubLangChanged();
    void screenshotDirectoryChanged();
    void recentFilesChanged();
    void windowGeometryChanged();

private:
    struct ResumeEntry {
        double position = 0.0;
        qint64 updatedAt = 0;
    };

    QString resumeFilePath() const;
    QString canonicalKey(const QString &path) const;
    void loadResumeStore();
    void saveResumeStore();

    QSettings settings_;
    double volume_ = 100.0;
    bool muted_ = false;
    int loopMode_ = 0;
    int replayGainMode_ = 0;
    bool playlistOpen_ = false;
    bool playlistDetached_ = false;
    bool resumeEnabled_ = true;
    bool hwdecEnabled_ = true;
    bool clickVideoToTogglePlay_ = true;
    QString preferredAudioLang_;
    QString preferredSubLang_;
    QString screenshotDirectory_;
    QStringList recentFiles_;

    int windowWidth_ = 1120;
    int windowHeight_ = 680;
    int windowX_ = 0;
    int windowY_ = 0;
    bool hasSavedWindowPos_ = false;

    QHash<QString, ResumeEntry> resumeEntries_;
    bool resumeDirty_ = false;
};
