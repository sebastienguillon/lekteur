#pragma once

#include "AppSettings.h"
#include "PlaylistModel.h"
#include "SleepInhibitor.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <mpv/client.h>

class PlayerEngine : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by application entry point")

    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY hasMediaChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY mediaModeChanged)
    Q_PROPERTY(bool hasAlbumArt READ hasAlbumArt NOTIFY mediaModeChanged)
    Q_PROPERTY(bool isAudioOnly READ isAudioOnly NOTIFY mediaModeChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(int loopMode READ loopMode NOTIFY loopModeChanged)
    Q_PROPERTY(int replayGainMode READ replayGainMode NOTIFY replayGainModeChanged)
    Q_PROPERTY(bool shuffleEnabled READ shuffleEnabled NOTIFY shuffleChanged)
    Q_PROPERTY(bool sleepInhibited READ sleepInhibited NOTIFY sleepInhibitedChanged)
    Q_PROPERTY(QString formatBadge READ formatBadge NOTIFY formatInfoChanged)
    Q_PROPERTY(QString audioFormatBadge READ audioFormatBadge NOTIFY formatInfoChanged)
    Q_PROPERTY(QString videoFormatBadge READ videoFormatBadge NOTIFY formatInfoChanged)
    Q_PROPERTY(double audioDelay READ audioDelay NOTIFY syncChanged)
    Q_PROPERTY(double subDelay READ subDelay NOTIFY syncChanged)
    Q_PROPERTY(double subScale READ subScale NOTIFY syncChanged)
    Q_PROPERTY(QString aspectRatio READ aspectRatio NOTIFY videoTransformChanged)
    Q_PROPERTY(int videoRotate READ videoRotate NOTIFY videoTransformChanged)
    Q_PROPERTY(QString mediaTitle READ mediaTitle NOTIFY metadataChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY metadataChanged)
    Q_PROPERTY(QString album READ album NOTIFY metadataChanged)
    Q_PROPERTY(int playlistPos READ playlistPos NOTIFY playlistPosChanged)
    Q_PROPERTY(int audioTrackCount READ audioTrackCount NOTIFY tracksChanged)
    Q_PROPERTY(int subtitleTrackCount READ subtitleTrackCount NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int currentAudioTrackId READ currentAudioTrackId NOTIFY tracksChanged)
    Q_PROPERTY(int currentSubtitleTrackId READ currentSubtitleTrackId NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int currentChapter READ currentChapter NOTIFY currentChapterChanged)
    Q_PROPERTY(PlaylistModel *playlistModel READ playlistModel CONSTANT)

public:
    enum LoopMode {
        LoopOff = 0,
        LoopTrack = 1,
        LoopPlaylist = 2,
    };
    Q_ENUM(LoopMode)

    enum ReplayGainMode {
        ReplayGainOff = 0,
        ReplayGainTrack = 1,
        ReplayGainAlbum = 2,
    };
    Q_ENUM(ReplayGainMode)

    explicit PlayerEngine(AppSettings *settings = nullptr, QObject *parent = nullptr);
    ~PlayerEngine() override;

    PlayerEngine(const PlayerEngine &) = delete;
    PlayerEngine &operator=(const PlayerEngine &) = delete;

    mpv_handle *mpvHandle() const { return mpv_; }
    void markRenderReady();

    bool paused() const { return paused_; }
    bool hasMedia() const { return hasMedia_; }
    bool hasVideo() const { return hasVideo_; }
    bool hasAlbumArt() const { return hasAlbumArt_; }
    bool isAudioOnly() const { return hasMedia_ && !hasVideo_ && audioTrackCount_ > 0; }
    double position() const { return position_; }
    double duration() const { return duration_; }
    double volume() const { return volume_; }
    bool muted() const { return muted_; }
    double speed() const { return speed_; }
    int loopMode() const { return loopMode_; }
    int replayGainMode() const { return replayGainMode_; }
    bool shuffleEnabled() const { return shuffleEnabled_; }
    bool sleepInhibited() const { return sleepInhibitor_.isInhibited(); }
    QString formatBadge() const { return formatBadge_; }
    QString audioFormatBadge() const { return audioFormatBadge_; }
    QString videoFormatBadge() const { return videoFormatBadge_; }
    double audioDelay() const { return audioDelay_; }
    double subDelay() const { return subDelay_; }
    double subScale() const { return subScale_; }
    QString aspectRatio() const { return aspectRatio_; }
    int videoRotate() const { return videoRotate_; }
    QString mediaTitle() const { return mediaTitle_; }
    QString artist() const { return artist_; }
    QString album() const { return album_; }
    int playlistPos() const { return playlistPos_; }
    int audioTrackCount() const { return audioTrackCount_; }
    int subtitleTrackCount() const { return subtitleTrackCount_; }
    QVariantList audioTracks() const { return audioTracks_; }
    QVariantList subtitleTracks() const { return subtitleTracks_; }
    int currentAudioTrackId() const { return currentAudioTrackId_; }
    int currentSubtitleTrackId() const { return currentSubtitleTrackId_; }
    QVariantList chapters() const { return chapters_; }
    int currentChapter() const { return currentChapter_; }
    PlaylistModel *playlistModel() { return &playlistModel_; }

    Q_INVOKABLE void openUrls(const QList<QUrl> &urls);
    Q_INVOKABLE void appendUrls(const QList<QUrl> &urls);
    Q_INVOKABLE void openLocalPaths(const QStringList &paths);
    Q_INVOKABLE void openStreamUrl(const QString &rawUrl, bool append = false);
    Q_INVOKABLE void addSubtitleUrls(const QList<QUrl> &urls);
    Q_INVOKABLE bool isSubtitleUrl(const QUrl &url) const;

    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE void moveIndex(int from, int to);
    Q_INVOKABLE void removeIndex(int index);
    Q_INVOKABLE void clearPlaylist();
    Q_INVOKABLE bool savePlaylistToUrl(const QUrl &url);
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seekAbsolute(double seconds);
    Q_INVOKABLE void seekRelative(double seconds);

    Q_INVOKABLE void setVolume(double vol, bool showOsd = true);
    Q_INVOKABLE void adjustVolume(double delta);
    Q_INVOKABLE void toggleMute();

    Q_INVOKABLE void setSpeed(double speed, bool showOsd = true);
    Q_INVOKABLE void stepSpeed(int direction);
    Q_INVOKABLE void resetSpeed();

    Q_INVOKABLE void setLoopMode(int mode, bool showOsd = true);
    Q_INVOKABLE void cycleLoopMode();
    Q_INVOKABLE void setReplayGainMode(int mode, bool showOsd = true);
    Q_INVOKABLE void cycleReplayGainMode();
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void showMediaInfo();

    Q_INVOKABLE void selectAudioTrack(int id);
    Q_INVOKABLE void selectSubtitleTrack(int id);
    Q_INVOKABLE void cycleAudioTrack();
    Q_INVOKABLE void cycleSubtitleTrack();

    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void previousChapter();
    Q_INVOKABLE void seekToChapter(int index);
    Q_INVOKABLE QString chapterTitleAt(double seconds) const;

    Q_INVOKABLE void frameStep();
    Q_INVOKABLE void frameBackStep();
    Q_INVOKABLE void takeScreenshot();

    Q_INVOKABLE void adjustAudioDelay(double deltaSeconds);
    Q_INVOKABLE void resetAudioDelay();
    Q_INVOKABLE void adjustSubDelay(double deltaSeconds);
    Q_INVOKABLE void resetSubDelay();
    Q_INVOKABLE void adjustSubScale(double delta);
    Q_INVOKABLE void resetSubScale();

    Q_INVOKABLE void setAspectRatio(const QString &ratio);
    Q_INVOKABLE void cycleAspectRatio();
    Q_INVOKABLE void setVideoRotate(int degrees);
    Q_INVOKABLE void rotateVideo(int deltaDegrees = 90);

    Q_INVOKABLE QString formatTime(double seconds) const;

signals:
    void pausedChanged();
    void hasMediaChanged();
    void mediaModeChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void loopModeChanged();
    void replayGainModeChanged();
    void shuffleChanged();
    void sleepInhibitedChanged();
    void formatInfoChanged();
    void syncChanged();
    void videoTransformChanged();
    void metadataChanged();
    void playlistPosChanged();
    void tracksChanged();
    void chaptersChanged();
    void currentChapterChanged();
    void osdRequested(const QString &text, double barValue, bool showBar);

private slots:
    void onMpvEvents();

private:
    static void wakeupCallback(void *ctx);
    void handleEvent(mpv_event *event);
    void handlePropertyChange(mpv_event_property *prop);
    void parseTrackList(const mpv_node *node);
    void parseChapterList(const mpv_node *node);
    void parsePlaylist(const mpv_node *node);
    void parseMetadata(const mpv_node *node);
    void parseVideoParams(const mpv_node *node);
    void parseAudioParams(const mpv_node *node);
    void rebuildFormatBadges();
    void loadPaths(const QStringList &paths, bool replaceExisting);
    void commandAsync(const QStringList &args);
    void updateSleepInhibition();
    void persistCurrentPosition(bool flushToDisk);
    void applyResumeForLoadedFile();
    void applyLoopModeToMpv();
    void applyReplayGainToMpv();
    void applyPreferencesToMpv();

    QPointer<AppSettings> settings_;
    mpv_handle *mpv_ = nullptr;
    PlaylistModel playlistModel_;
    SleepInhibitor sleepInhibitor_;
    bool renderReady_ = false;
    QStringList pendingPaths_;
    bool pendingReplace_ = true;

    bool paused_ = true;
    bool hasMedia_ = false;
    bool hasVideo_ = false;
    bool hasAlbumArt_ = false;
    bool eofReached_ = false;
    double position_ = 0.0;
    double duration_ = 0.0;
    double lastSavedPos_ = -1.0;
    double volume_ = 100.0;
    bool muted_ = false;
    double speed_ = 1.0;
    int loopMode_ = LoopOff;
    int replayGainMode_ = ReplayGainOff;
    bool shuffleEnabled_ = false;

    QString videoCodec_;
    QString hwdecCurrent_;
    int videoWidth_ = 0;
    int videoHeight_ = 0;
    double containerFps_ = 0.0;
    bool isHdr_ = false;
    QString audioCodec_;
    int audioSampleRate_ = 0;
    int audioChannelCount_ = 0;
    QString audioChannels_;
    QString audioSampleFormat_;
    double audioBitrate_ = 0.0;
    QString videoFormatBadge_;
    QString audioFormatBadge_;
    QString formatBadge_;
    double audioDelay_ = 0.0;
    double subDelay_ = 0.0;
    double subScale_ = 1.0;
    QString aspectRatio_ = QStringLiteral("auto");
    int videoRotate_ = 0;

    QString currentPath_;
    QString mediaTitle_;
    QString fallbackFilename_;
    QString artist_;
    QString album_;
    int playlistPos_ = -1;

    int audioTrackCount_ = 0;
    int subtitleTrackCount_ = 0;
    QVariantList audioTracks_;
    QVariantList subtitleTracks_;
    int currentAudioTrackId_ = 0;
    int currentSubtitleTrackId_ = 0;

    QVariantList chapters_;
    int currentChapter_ = -1;
};
