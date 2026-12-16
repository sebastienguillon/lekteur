#include "PlayerEngine.h"

#include <QDebug>
#include <QFileInfo>
#include <QMetaObject>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace {

enum PropertyId : uint64_t {
    PropPause = 1,
    PropTimePos,
    PropDuration,
    PropVolume,
    PropMute,
    PropMediaTitle,
    PropFilename,
    PropMetadata,
    PropTrackList,
    PropPlaylist,
    PropPlaylistPos,
    PropIdleActive,
    PropEofReached,
};

QString nodeToString(const mpv_node &node) {
    if (node.format == MPV_FORMAT_STRING && node.u.string) {
        return QString::fromUtf8(node.u.string);
    }
    return {};
}

bool nodeToBool(const mpv_node &node, bool fallback = false) {
    if (node.format == MPV_FORMAT_FLAG) {
        return node.u.flag != 0;
    }
    return fallback;
}

} // namespace

PlayerEngine::PlayerEngine(QObject *parent)
    : QObject(parent) {
    mpv_ = mpv_create();
    if (!mpv_) {
        throw std::runtime_error("Failed to create mpv instance");
    }

    mpv_set_option_string(mpv_, "vo", "libmpv");
    mpv_set_option_string(mpv_, "hwdec", "auto-safe");
    mpv_set_option_string(mpv_, "keep-open", "yes");
    mpv_set_option_string(mpv_, "audio-display", "embedded-first");
    mpv_set_option_string(mpv_, "gapless-audio", "weak");
    mpv_set_option_string(mpv_, "osd-level", "0");
    mpv_set_option_string(mpv_, "terminal", "no");
    mpv_set_option_string(mpv_, "input-default-bindings", "no");
    mpv_set_option_string(mpv_, "input-vo-keyboard", "no");
    mpv_set_option_string(mpv_, "volume-max", "130");
    mpv_set_option_string(mpv_, "audio-client-name", "Lekteur");

    if (mpv_initialize(mpv_) < 0) {
        mpv_terminate_destroy(mpv_);
        mpv_ = nullptr;
        throw std::runtime_error("Failed to initialize mpv");
    }

    mpv_observe_property(mpv_, PropPause, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, PropTimePos, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropDuration, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropVolume, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropMute, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, PropMediaTitle, "media-title", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropFilename, "filename", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropMetadata, "metadata", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropTrackList, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropPlaylist, "playlist", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropPlaylistPos, "playlist-pos", MPV_FORMAT_INT64);
    mpv_observe_property(mpv_, PropIdleActive, "idle-active", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, PropEofReached, "eof-reached", MPV_FORMAT_FLAG);

    mpv_set_wakeup_callback(mpv_, &PlayerEngine::wakeupCallback, this);
}

PlayerEngine::~PlayerEngine() {
    if (mpv_) {
        mpv_set_wakeup_callback(mpv_, nullptr, nullptr);
        mpv_terminate_destroy(mpv_);
        mpv_ = nullptr;
    }
}

void PlayerEngine::wakeupCallback(void *ctx) {
    auto *self = static_cast<PlayerEngine *>(ctx);
    QMetaObject::invokeMethod(self, &PlayerEngine::onMpvEvents, Qt::QueuedConnection);
}

void PlayerEngine::onMpvEvents() {
    while (mpv_) {
        mpv_event *event = mpv_wait_event(mpv_, 0);
        if (!event || event->event_id == MPV_EVENT_NONE) {
            break;
        }
        handleEvent(event);
    }
}

void PlayerEngine::handleEvent(mpv_event *event) {
    switch (event->event_id) {
    case MPV_EVENT_PROPERTY_CHANGE:
        handlePropertyChange(static_cast<mpv_event_property *>(event->data));
        break;
    case MPV_EVENT_END_FILE: {
        const auto *endFile = static_cast<const mpv_event_end_file *>(event->data);
        if (endFile && endFile->reason == MPV_END_FILE_REASON_ERROR) {
            emit osdRequested(
                QStringLiteral("Playback error: %1").arg(QString::fromUtf8(mpv_error_string(endFile->error))),
                0.0,
                false);
        }
        break;
    }
    default:
        break;
    }
}

void PlayerEngine::handlePropertyChange(mpv_event_property *prop) {
    if (!prop || !prop->name) {
        return;
    }

    if (std::strcmp(prop->name, "pause") == 0 && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (paused_ != val) {
            paused_ = val;
            emit pausedChanged();
        }
    } else if (std::strcmp(prop->name, "time-pos") == 0) {
        const double val = (prop->format == MPV_FORMAT_DOUBLE) ? *static_cast<double *>(prop->data) : 0.0;
        if (std::abs(position_ - val) > 0.02 || val == 0.0) {
            position_ = std::max(0.0, val);
            emit positionChanged();
        }
    } else if (std::strcmp(prop->name, "duration") == 0) {
        const double val = (prop->format == MPV_FORMAT_DOUBLE) ? *static_cast<double *>(prop->data) : 0.0;
        const double clean = std::max(0.0, val);
        if (std::abs(duration_ - clean) > 0.01 || clean == 0.0) {
            duration_ = clean;
            emit durationChanged();
        }
    } else if (std::strcmp(prop->name, "volume") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(volume_ - val) > 0.01) {
            volume_ = val;
            emit volumeChanged();
        }
    } else if (std::strcmp(prop->name, "mute") == 0 && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (muted_ != val) {
            muted_ = val;
            emit mutedChanged();
        }
    } else if (std::strcmp(prop->name, "media-title") == 0) {
        const QString val = (prop->format == MPV_FORMAT_STRING && *static_cast<char **>(prop->data))
            ? QString::fromUtf8(*static_cast<char **>(prop->data))
            : fallbackFilename_;
        if (mediaTitle_ != val) {
            mediaTitle_ = val;
            emit metadataChanged();
        }
    } else if (std::strcmp(prop->name, "filename") == 0) {
        fallbackFilename_ = (prop->format == MPV_FORMAT_STRING && *static_cast<char **>(prop->data))
            ? QString::fromUtf8(*static_cast<char **>(prop->data))
            : QString{};
        if (mediaTitle_.isEmpty() && !fallbackFilename_.isEmpty()) {
            mediaTitle_ = fallbackFilename_;
            emit metadataChanged();
        }
    } else if (std::strcmp(prop->name, "metadata") == 0) {
        parseMetadata(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "track-list") == 0) {
        parseTrackList(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "playlist") == 0) {
        parsePlaylist(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "playlist-pos") == 0) {
        const int val = (prop->format == MPV_FORMAT_INT64)
            ? static_cast<int>(*static_cast<int64_t *>(prop->data))
            : -1;
        if (playlistPos_ != val) {
            playlistPos_ = val;
            playlistModel_.setCurrentIndex(val);
            emit playlistPosChanged();
        }
    } else if (std::strcmp(prop->name, "idle-active") == 0 && prop->format == MPV_FORMAT_FLAG) {
        const bool idle = *static_cast<int *>(prop->data) != 0;
        const bool nextHasMedia = !idle;
        if (hasMedia_ != nextHasMedia) {
            hasMedia_ = nextHasMedia;
            emit hasMediaChanged();
            emit mediaModeChanged();
        }
        if (idle) {
            position_ = 0.0;
            duration_ = 0.0;
            hasVideo_ = false;
            hasAlbumArt_ = false;
            mediaTitle_.clear();
            artist_.clear();
            album_.clear();
            emit positionChanged();
            emit durationChanged();
            emit mediaModeChanged();
            emit metadataChanged();
        }
    } else if (std::strcmp(prop->name, "eof-reached") == 0 && prop->format == MPV_FORMAT_FLAG) {
        eofReached_ = *static_cast<int *>(prop->data) != 0;
    }
}

void PlayerEngine::parseTrackList(const mpv_node *node) {
    bool foundVideo = false;
    bool foundAlbumArt = false;
    int audioCount = 0;
    int subCount = 0;

    if (node && node->format == MPV_FORMAT_NODE_ARRAY && node->u.list) {
        for (int i = 0; i < node->u.list->num; ++i) {
            const mpv_node &track = node->u.list->values[i];
            if (track.format != MPV_FORMAT_NODE_MAP || !track.u.list) {
                continue;
            }
            QString type;
            bool isAlbumArt = false;
            for (int j = 0; j < track.u.list->num; ++j) {
                const char *key = track.u.list->keys[j];
                const mpv_node &val = track.u.list->values[j];
                if (std::strcmp(key, "type") == 0) {
                    type = nodeToString(val);
                } else if (std::strcmp(key, "albumart") == 0) {
                    isAlbumArt = nodeToBool(val);
                }
            }
            if (type == QLatin1String("video")) {
                if (isAlbumArt) {
                    foundAlbumArt = true;
                } else {
                    foundVideo = true;
                }
            } else if (type == QLatin1String("audio")) {
                ++audioCount;
            } else if (type == QLatin1String("sub")) {
                ++subCount;
            }
        }
    }

    const bool modeChanged = (hasVideo_ != foundVideo) || (hasAlbumArt_ != foundAlbumArt);
    hasVideo_ = foundVideo;
    hasAlbumArt_ = foundAlbumArt;
    if (modeChanged) {
        emit mediaModeChanged();
    }

    if (audioTrackCount_ != audioCount || subtitleTrackCount_ != subCount) {
        audioTrackCount_ = audioCount;
        subtitleTrackCount_ = subCount;
        emit tracksChanged();
    }
}

void PlayerEngine::parsePlaylist(const mpv_node *node) {
    std::vector<PlaylistItem> items;
    if (node && node->format == MPV_FORMAT_NODE_ARRAY && node->u.list) {
        items.reserve(static_cast<std::size_t>(node->u.list->num));
        for (int i = 0; i < node->u.list->num; ++i) {
            const mpv_node &entry = node->u.list->values[i];
            if (entry.format != MPV_FORMAT_NODE_MAP || !entry.u.list) {
                continue;
            }
            PlaylistItem item;
            for (int j = 0; j < entry.u.list->num; ++j) {
                const char *key = entry.u.list->keys[j];
                const mpv_node &val = entry.u.list->values[j];
                if (std::strcmp(key, "filename") == 0) {
                    item.path = nodeToString(val);
                } else if (std::strcmp(key, "title") == 0) {
                    item.title = nodeToString(val);
                } else if (std::strcmp(key, "current") == 0) {
                    item.isCurrent = nodeToBool(val);
                }
            }
            if (item.title.isEmpty()) {
                const QFileInfo fi(item.path);
                item.title = fi.fileName().isEmpty() ? item.path : fi.fileName();
            }
            items.push_back(std::move(item));
        }
    }
    playlistModel_.setItems(std::move(items));
}

void PlayerEngine::parseMetadata(const mpv_node *node) {
    QString nextArtist;
    QString nextAlbum;
    QString nextTitle;

    if (node && node->format == MPV_FORMAT_NODE_MAP && node->u.list) {
        for (int i = 0; i < node->u.list->num; ++i) {
            const QString key = QString::fromUtf8(node->u.list->keys[i]).toLower();
            const QString val = nodeToString(node->u.list->values[i]);
            if (val.isEmpty()) {
                continue;
            }
            if (key == QLatin1String("artist") || key == QLatin1String("album_artist")) {
                if (nextArtist.isEmpty() || key == QLatin1String("artist")) {
                    nextArtist = val;
                }
            } else if (key == QLatin1String("album")) {
                nextAlbum = val;
            } else if (key == QLatin1String("title")) {
                nextTitle = val;
            }
        }
    }

    bool changed = false;
    if (artist_ != nextArtist) {
        artist_ = nextArtist;
        changed = true;
    }
    if (album_ != nextAlbum) {
        album_ = nextAlbum;
        changed = true;
    }
    if (!nextTitle.isEmpty() && mediaTitle_ != nextTitle) {
        mediaTitle_ = nextTitle;
        changed = true;
    }
    if (changed) {
        emit metadataChanged();
    }
}

void PlayerEngine::openUrls(const QList<QUrl> &urls) {
    QStringList paths;
    paths.reserve(urls.size());
    for (const QUrl &url : urls) {
        if (url.isLocalFile()) {
            paths.push_back(url.toLocalFile());
        } else if (url.isValid() && !url.isEmpty()) {
            paths.push_back(url.toString());
        }
    }
    loadPaths(paths, true);
}

void PlayerEngine::appendUrls(const QList<QUrl> &urls) {
    QStringList paths;
    paths.reserve(urls.size());
    for (const QUrl &url : urls) {
        if (url.isLocalFile()) {
            paths.push_back(url.toLocalFile());
        } else if (url.isValid() && !url.isEmpty()) {
            paths.push_back(url.toString());
        }
    }
    loadPaths(paths, false);
}

void PlayerEngine::openLocalPaths(const QStringList &paths) {
    loadPaths(paths, true);
}

void PlayerEngine::markRenderReady() {
    if (renderReady_) {
        return;
    }
    renderReady_ = true;
    if (!pendingPaths_.isEmpty()) {
        QStringList paths = std::move(pendingPaths_);
        pendingPaths_.clear();
        const bool replace = pendingReplace_;
        loadPaths(paths, replace);
    }
}

void PlayerEngine::loadPaths(const QStringList &paths, bool replaceExisting) {
    if (!mpv_ || paths.isEmpty()) {
        return;
    }
    if (!renderReady_) {
        if (replaceExisting) {
            pendingPaths_ = paths;
            pendingReplace_ = true;
        } else {
            pendingPaths_.append(paths);
        }
        return;
    }

    const bool shouldReplaceFirst = replaceExisting || !hasMedia_;
    for (int i = 0; i < paths.size(); ++i) {
        const QString mode = (i == 0 && shouldReplaceFirst)
            ? QStringLiteral("replace")
            : QStringLiteral("append-play");
        commandAsync({QStringLiteral("loadfile"), paths[i], mode});
    }

    int unpause = 0;
    mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &unpause);
}

void PlayerEngine::playIndex(int index) {
    if (!mpv_ || index < 0) {
        return;
    }
    int64_t pos = index;
    mpv_set_property_async(mpv_, 0, "playlist-pos", MPV_FORMAT_INT64, &pos);
    int unpause = 0;
    mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &unpause);
}

void PlayerEngine::removeIndex(int index) {
    if (!mpv_ || index < 0) {
        return;
    }
    commandAsync({QStringLiteral("playlist-remove"), QString::number(index)});
}

void PlayerEngine::clearPlaylist() {
    if (!mpv_) {
        return;
    }
    commandAsync({QStringLiteral("stop")});
    commandAsync({QStringLiteral("playlist-clear")});
}

void PlayerEngine::togglePlayPause() {
    if (!mpv_ || !hasMedia_) {
        return;
    }
    if (eofReached_ && paused_) {
        seekAbsolute(0.0);
        int unpause = 0;
        mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &unpause);
        emit osdRequested(QStringLiteral("Play"), 0.0, false);
        return;
    }
    const bool nextPaused = !paused_;
    int flag = nextPaused ? 1 : 0;
    mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &flag);
    emit osdRequested(nextPaused ? QStringLiteral("Paused") : QStringLiteral("Playing"), 0.0, false);
}

void PlayerEngine::stop() {
    if (!mpv_) {
        return;
    }
    commandAsync({QStringLiteral("stop")});
}

void PlayerEngine::next() {
    if (!mpv_) {
        return;
    }
    commandAsync({QStringLiteral("playlist-next"), QStringLiteral("weak")});
}

void PlayerEngine::previous() {
    if (!mpv_) {
        return;
    }
    commandAsync({QStringLiteral("playlist-prev"), QStringLiteral("weak")});
}

void PlayerEngine::seekAbsolute(double seconds) {
    if (!mpv_ || !hasMedia_) {
        return;
    }
    const double clamped = std::clamp(seconds, 0.0, duration_ > 0.0 ? duration_ : seconds);
    commandAsync({QStringLiteral("seek"), QString::number(clamped, 'f', 3), QStringLiteral("absolute")});
}

void PlayerEngine::seekRelative(double seconds) {
    if (!mpv_ || !hasMedia_) {
        return;
    }
    const double target = std::clamp(position_ + seconds, 0.0, duration_ > 0.0 ? duration_ : std::max(0.0, position_ + seconds));
    commandAsync({QStringLiteral("seek"), QString::number(seconds, 'f', 3), QStringLiteral("relative")});
    const double ratio = duration_ > 0.0 ? (target / duration_) : 0.0;
    const QString prefix = seconds >= 0.0 ? QStringLiteral("+") : QStringLiteral("");
    emit osdRequested(
        QStringLiteral("%1%2s  •  %3 / %4")
            .arg(prefix)
            .arg(static_cast<int>(std::lround(seconds)))
            .arg(formatTime(target), formatTime(duration_)),
        ratio,
        duration_ > 0.0);
}

void PlayerEngine::setVolume(double vol, bool showOsd) {
    if (!mpv_) {
        return;
    }
    double clamped = std::clamp(vol, 0.0, 130.0);
    mpv_set_property_async(mpv_, 0, "volume", MPV_FORMAT_DOUBLE, &clamped);
    if (muted_ && clamped > 0.0) {
        int unmute = 0;
        mpv_set_property_async(mpv_, 0, "mute", MPV_FORMAT_FLAG, &unmute);
    }
    if (showOsd) {
        emit osdRequested(
            QStringLiteral("Volume %1%").arg(static_cast<int>(std::lround(clamped))),
            clamped / 130.0,
            true);
    }
}

void PlayerEngine::adjustVolume(double delta) {
    setVolume(volume_ + delta, true);
}

void PlayerEngine::toggleMute() {
    if (!mpv_) {
        return;
    }
    const bool nextMuted = !muted_;
    int flag = nextMuted ? 1 : 0;
    mpv_set_property_async(mpv_, 0, "mute", MPV_FORMAT_FLAG, &flag);
    emit osdRequested(
        nextMuted ? QStringLiteral("Muted") : QStringLiteral("Volume %1%").arg(static_cast<int>(std::lround(volume_))),
        nextMuted ? 0.0 : (volume_ / 130.0),
        true);
}

void PlayerEngine::cycleAudioTrack() {
    if (!mpv_ || audioTrackCount_ <= 1) {
        return;
    }
    commandAsync({QStringLiteral("cycle"), QStringLiteral("audio")});
    emit osdRequested(QStringLiteral("Switched Audio Track"), 0.0, false);
}

void PlayerEngine::cycleSubtitleTrack() {
    if (!mpv_ || subtitleTrackCount_ <= 0) {
        return;
    }
    commandAsync({QStringLiteral("cycle"), QStringLiteral("sub")});
    emit osdRequested(QStringLiteral("Switched Subtitle Track"), 0.0, false);
}

QString PlayerEngine::formatTime(double seconds) const {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        seconds = 0.0;
    }
    const qint64 total = static_cast<qint64>(std::floor(seconds));
    const qint64 h = total / 3600;
    const qint64 m = (total % 3600) / 60;
    const qint64 s = total % 60;
    if (h > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(h)
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(m, 2, 10, QLatin1Char('0'))
        .arg(s, 2, 10, QLatin1Char('0'));
}

void PlayerEngine::commandAsync(const QStringList &args) {
    if (!mpv_ || args.isEmpty()) {
        return;
    }
    std::vector<QByteArray> utf8;
    utf8.reserve(static_cast<std::size_t>(args.size()));
    std::vector<const char *> cArgs;
    cArgs.reserve(static_cast<std::size_t>(args.size()) + 1);
    for (const QString &arg : args) {
        utf8.push_back(arg.toUtf8());
        cArgs.push_back(utf8.back().constData());
    }
    cArgs.push_back(nullptr);
    mpv_command_async(mpv_, 0, cArgs.data());
}
