#include "MediaSession.h"

#include <cmath>

#if defined(Q_OS_WIN)
#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <windows.h>

namespace {

class WindowsMediaKeyFilter : public QAbstractNativeEventFilter {
public:
    explicit WindowsMediaKeyFilter(PlayerEngine *player)
        : player_(player) {}

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override {
        if (!player_ || (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG")) {
            return false;
        }
        const auto *msg = static_cast<const MSG *>(message);
        if (!msg || msg->message != WM_APPCOMMAND) {
            return false;
        }

        const unsigned int cmd = GET_APPCOMMAND_LPARAM(msg->lParam);
        switch (cmd) {
        case APPCOMMAND_MEDIA_PLAY_PAUSE:
            player_->togglePlayPause();
            break;
        case APPCOMMAND_MEDIA_PLAY:
            if (player_->hasMedia() && player_->paused()) {
                player_->togglePlayPause();
            }
            break;
        case APPCOMMAND_MEDIA_PAUSE:
            if (player_->hasMedia() && !player_->paused()) {
                player_->togglePlayPause();
            }
            break;
        case APPCOMMAND_MEDIA_STOP:
            player_->stop();
            break;
        case APPCOMMAND_MEDIA_NEXTTRACK:
            player_->next();
            break;
        case APPCOMMAND_MEDIA_PREVIOUSTRACK:
            player_->previous();
            break;
        case APPCOMMAND_MEDIA_FAST_FORWARD:
            player_->seekRelative(10.0);
            break;
        case APPCOMMAND_MEDIA_REWIND:
            player_->seekRelative(-10.0);
            break;
        default:
            return false;
        }

        if (result) {
            *result = 1;
        }
        return true;
    }

private:
    QPointer<PlayerEngine> player_;
};

} // namespace
#endif

#if defined(Q_OS_LINUX) && defined(LEKTEUR_HAS_DBUS)
#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QVariantMap>

namespace {

constexpr const char *kMprisPath = "/org/mpris/MediaPlayer2";
constexpr const char *kMprisRootIface = "org.mpris.MediaPlayer2";
constexpr const char *kMprisPlayerIface = "org.mpris.MediaPlayer2.Player";
constexpr const char *kDbusPropsIface = "org.freedesktop.DBus.Properties";

class MprisRootAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")

    Q_PROPERTY(bool CanQuit READ canQuit CONSTANT)
    Q_PROPERTY(bool CanRaise READ canRaise CONSTANT)
    Q_PROPERTY(bool HasTrackList READ hasTrackList CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes CONSTANT)

public:
    MprisRootAdaptor(QObject *parent, std::function<void()> raiseCb, std::function<void()> quitCb)
        : QDBusAbstractAdaptor(parent),
          raiseCb_(std::move(raiseCb)),
          quitCb_(std::move(quitCb)) {}

    bool canQuit() const { return static_cast<bool>(quitCb_); }
    bool canRaise() const { return static_cast<bool>(raiseCb_); }
    bool hasTrackList() const { return false; }
    QString identity() const { return QStringLiteral("Lekteur"); }
    QString desktopEntry() const { return QStringLiteral("lekteur"); }
    QStringList supportedUriSchemes() const { return {QStringLiteral("file"), QStringLiteral("http"), QStringLiteral("https")}; }
    QStringList supportedMimeTypes() const {
        return {
            QStringLiteral("video/mp4"),
            QStringLiteral("video/x-matroska"),
            QStringLiteral("video/webm"),
            QStringLiteral("audio/flac"),
            QStringLiteral("audio/mpeg"),
            QStringLiteral("audio/ogg"),
            QStringLiteral("audio/opus"),
        };
    }

public slots:
    void Raise() {
        if (raiseCb_) {
            raiseCb_();
        }
    }
    void Quit() {
        if (quitCb_) {
            quitCb_();
        }
    }

private:
    std::function<void()> raiseCb_;
    std::function<void()> quitCb_;
};

class MprisPlayerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")

    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ minimumRate CONSTANT)
    Q_PROPERTY(double MaximumRate READ maximumRate CONSTANT)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl CONSTANT)

public:
    MprisPlayerAdaptor(QObject *parent, PlayerEngine *player)
        : QDBusAbstractAdaptor(parent),
          player_(player) {}

    QString playbackStatus() const {
        if (!player_ || !player_->hasMedia()) {
            return QStringLiteral("Stopped");
        }
        return player_->paused() ? QStringLiteral("Paused") : QStringLiteral("Playing");
    }

    double rate() const { return player_ ? player_->speed() : 1.0; }
    void setRate(double r) {
        if (player_) {
            player_->setSpeed(r, false);
        }
    }

    QVariantMap metadata() const {
        QVariantMap map;
        if (!player_ || !player_->hasMedia()) {
            return map;
        }
        const int trackIdx = std::max(0, player_->playlistPos());
        map.insert(
            QStringLiteral("mpris:trackid"),
            QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/lekteur/track/%1").arg(trackIdx))));
        if (player_->duration() > 0.0) {
            map.insert(QStringLiteral("mpris:length"), static_cast<qlonglong>(player_->duration() * 1000000.0));
        }
        if (!player_->mediaTitle().isEmpty()) {
            map.insert(QStringLiteral("xesam:title"), player_->mediaTitle());
        }
        if (!player_->artist().isEmpty()) {
            map.insert(QStringLiteral("xesam:artist"), QStringList{player_->artist()});
        }
        if (!player_->album().isEmpty()) {
            map.insert(QStringLiteral("xesam:album"), player_->album());
        }
        return map;
    }

    double volume() const { return player_ ? (player_->volume() / 100.0) : 1.0; }
    void setVolume(double v) {
        if (player_) {
            player_->setVolume(v * 100.0, false);
        }
    }

    qlonglong position() const {
        return player_ ? static_cast<qlonglong>(player_->position() * 1000000.0) : 0;
    }

    double minimumRate() const { return 0.25; }
    double maximumRate() const { return 4.0; }
    bool canGoNext() const { return player_ && player_->playlistModel()->totalCount() > 1; }
    bool canGoPrevious() const { return player_ && player_->playlistModel()->totalCount() > 1; }
    bool canPlay() const { return player_ && player_->hasMedia(); }
    bool canPause() const { return player_ && player_->hasMedia(); }
    bool canSeek() const { return player_ && player_->hasMedia() && player_->duration() > 0.0; }
    bool canControl() const { return true; }

    void emitPropertiesChanged() {
        QVariantMap changed;
        changed.insert(QStringLiteral("PlaybackStatus"), playbackStatus());
        changed.insert(QStringLiteral("Metadata"), metadata());
        changed.insert(QStringLiteral("Rate"), rate());
        changed.insert(QStringLiteral("Volume"), volume());
        changed.insert(QStringLiteral("CanGoNext"), canGoNext());
        changed.insert(QStringLiteral("CanGoPrevious"), canGoPrevious());
        changed.insert(QStringLiteral("CanPlay"), canPlay());
        changed.insert(QStringLiteral("CanPause"), canPause());
        changed.insert(QStringLiteral("CanSeek"), canSeek());

        QDBusMessage sig = QDBusMessage::createSignal(
            QString::fromLatin1(kMprisPath),
            QString::fromLatin1(kDbusPropsIface),
            QStringLiteral("PropertiesChanged"));
        sig << QString::fromLatin1(kMprisPlayerIface) << changed << QStringList{};
        QDBusConnection::sessionBus().send(sig);
    }

public slots:
    void Next() {
        if (player_) {
            player_->next();
        }
    }
    void Previous() {
        if (player_) {
            player_->previous();
        }
    }
    void Pause() {
        if (player_ && player_->hasMedia() && !player_->paused()) {
            player_->togglePlayPause();
        }
    }
    void PlayPause() {
        if (player_) {
            player_->togglePlayPause();
        }
    }
    void Stop() {
        if (player_) {
            player_->stop();
        }
    }
    void Play() {
        if (player_ && player_->hasMedia() && player_->paused()) {
            player_->togglePlayPause();
        }
    }
    void Seek(qlonglong offsetUs) {
        if (player_) {
            player_->seekRelative(static_cast<double>(offsetUs) / 1000000.0);
        }
    }
    void SetPosition(const QDBusObjectPath & /*trackId*/, qlonglong positionUs) {
        if (player_) {
            player_->seekAbsolute(static_cast<double>(positionUs) / 1000000.0);
        }
    }
    void OpenUri(const QString &uri) {
        if (player_ && !uri.isEmpty()) {
            player_->openUrls({QUrl(uri)});
        }
    }

private:
    QPointer<PlayerEngine> player_;
};

struct LinuxMprisState {
    QString serviceName;
    QObject *host = nullptr;
    MprisPlayerAdaptor *playerAdaptor = nullptr;
    bool registered = false;
};

} // namespace

#include "MediaSession.moc"
#endif

MediaSession::MediaSession(
    PlayerEngine *player,
    std::function<void()> raiseWindow,
    std::function<void()> quitApp,
    QObject *parent)
    : QObject(parent),
      player_(player),
      raiseWindow_(std::move(raiseWindow)),
      quitApp_(std::move(quitApp)) {
    initPlatform();

    if (player_) {
        connect(player_, &PlayerEngine::pausedChanged, this, &MediaSession::syncNowPlaying);
        connect(player_, &PlayerEngine::hasMediaChanged, this, &MediaSession::syncNowPlaying);
        connect(player_, &PlayerEngine::metadataChanged, this, &MediaSession::syncNowPlaying);
        connect(player_, &PlayerEngine::durationChanged, this, &MediaSession::syncNowPlaying);
        connect(player_, &PlayerEngine::speedChanged, this, &MediaSession::syncNowPlaying);
        connect(player_, &PlayerEngine::volumeChanged, this, &MediaSession::syncNowPlaying);
        connect(player_, &PlayerEngine::playlistPosChanged, this, &MediaSession::syncNowPlaying);
        connect(player_, &PlayerEngine::positionChanged, this, [this]() {
            if (!player_) {
                return;
            }
            const double pos = player_->position();
            // Only resync OS Now Playing clock on seeks / jumps (> 1.5s discontinuity).
            if (lastSyncedPos_ < 0.0 || std::abs(pos - lastSyncedPos_) > 1.5) {
                syncNowPlaying();
            } else {
                lastSyncedPos_ = pos;
            }
        });
    }
}

MediaSession::~MediaSession() {
    shutdownPlatform();
}

void MediaSession::syncNowPlaying() {
    if (player_) {
        lastSyncedPos_ = player_->position();
    }
    updatePlatformNowPlaying();
}

#if !defined(Q_OS_MACOS)
void MediaSession::initPlatform() {
#if defined(Q_OS_LINUX) && defined(LEKTEUR_HAS_DBUS)
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }

    auto *state = new LinuxMprisState();
    state->host = new QObject(this);
    new MprisRootAdaptor(state->host, raiseWindow_, quitApp_);
    state->playerAdaptor = new MprisPlayerAdaptor(state->host, player_);

    state->serviceName = QStringLiteral("org.mpris.MediaPlayer2.lekteur");
    if (!bus.registerService(state->serviceName)) {
        state->serviceName = QStringLiteral("org.mpris.MediaPlayer2.lekteur.instance%1")
            .arg(QCoreApplication::applicationPid());
        if (!bus.registerService(state->serviceName)) {
            delete state->host;
            delete state;
            return;
        }
    }

    if (!bus.registerObject(QString::fromLatin1(kMprisPath), state->host)) {
        bus.unregisterService(state->serviceName);
        delete state->host;
        delete state;
        return;
    }

    state->registered = true;
    platformState_ = state;
#elif defined(Q_OS_WIN)
    if (QCoreApplication *app = QCoreApplication::instance()) {
        auto *filter = new WindowsMediaKeyFilter(player_);
        app->installNativeEventFilter(filter);
        platformState_ = filter;
    }
#endif
}

void MediaSession::shutdownPlatform() {
#if defined(Q_OS_LINUX) && defined(LEKTEUR_HAS_DBUS)
    auto *state = static_cast<LinuxMprisState *>(platformState_);
    if (!state) {
        return;
    }
    if (state->registered) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        bus.unregisterObject(QString::fromLatin1(kMprisPath));
        bus.unregisterService(state->serviceName);
    }
    delete state->host;
    delete state;
    platformState_ = nullptr;
#elif defined(Q_OS_WIN)
    auto *filter = static_cast<WindowsMediaKeyFilter *>(platformState_);
    if (!filter) {
        return;
    }
    if (QCoreApplication *app = QCoreApplication::instance()) {
        app->removeNativeEventFilter(filter);
    }
    delete filter;
    platformState_ = nullptr;
#endif
}

void MediaSession::updatePlatformNowPlaying() {
#if defined(Q_OS_LINUX) && defined(LEKTEUR_HAS_DBUS)
    auto *state = static_cast<LinuxMprisState *>(platformState_);
    if (state && state->registered && state->playerAdaptor) {
        state->playerAdaptor->emitPropertiesChanged();
    }
#endif
}
#endif
