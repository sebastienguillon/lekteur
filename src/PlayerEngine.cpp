#include "PlayerEngine.h"

#include "MediaScanner.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QSet>
#include <QVariantMap>
#include <algorithm>
#include <array>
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
    PropSpeed,
    PropMediaTitle,
    PropFilename,
    PropPath,
    PropMetadata,
    PropTrackList,
    PropChapterList,
    PropChapter,
    PropPlaylist,
    PropPlaylistPos,
    PropIdleActive,
    PropEofReached,
    PropVideoCodec,
    PropHwdecCurrent,
    PropVideoParams,
    PropContainerFps,
    PropAudioCodecName,
    PropAudioParams,
    PropAudioBitrate,
    PropAudioDelay,
    PropSubDelay,
    PropSubScale,
};

constexpr std::array<double, 11> kSpeedSteps = {
    0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0, 4.0,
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

int64_t nodeToInt(const mpv_node &node, int64_t fallback = 0) {
    if (node.format == MPV_FORMAT_INT64) {
        return node.u.int64;
    }
    return fallback;
}

double nodeToDouble(const mpv_node &node, double fallback = 0.0) {
    if (node.format == MPV_FORMAT_DOUBLE) {
        return node.u.double_;
    }
    if (node.format == MPV_FORMAT_INT64) {
        return static_cast<double>(node.u.int64);
    }
    return fallback;
}

QString formatTrackLabel(int id, const QString &title, const QString &lang, const QString &codec, bool external) {
    QStringList parts;
    if (!lang.isEmpty()) {
        parts.push_back(lang.toUpper());
    }
    if (!title.isEmpty()) {
        parts.push_back(title);
    }
    if (parts.isEmpty()) {
        parts.push_back(QStringLiteral("Track %1").arg(id));
    }

    QString label = parts.join(QStringLiteral(" — "));
    if (!codec.isEmpty()) {
        label += QStringLiteral(" [%1]").arg(codec.toUpper());
    }
    if (external) {
        label += QStringLiteral(" (External)");
    }
    return label;
}

QString formatSpeedText(double speed) {
    QString s = QString::number(speed, 'f', 2);
    while (s.endsWith(QLatin1Char('0')) && !s.endsWith(QStringLiteral(".0"))) {
        s.chop(1);
    }
    return QStringLiteral("Speed %1×").arg(s);
}

QString humanizeHwdec(const QString &hwdec) {
    const QString h = hwdec.toLower();
    if (h.isEmpty() || h == QLatin1String("no") || h == QLatin1String("none")) {
        return {};
    }
    if (h.contains(QLatin1String("videotoolbox"))) {
        return QStringLiteral("VideoToolbox");
    }
    if (h.contains(QLatin1String("vaapi"))) {
        return QStringLiteral("VA-API");
    }
    if (h.contains(QLatin1String("nvdec")) || h.contains(QLatin1String("cuda"))) {
        return QStringLiteral("NVDEC");
    }
    if (h.contains(QLatin1String("d3d11"))) {
        return QStringLiteral("D3D11VA");
    }
    if (h.contains(QLatin1String("dxva"))) {
        return QStringLiteral("DXVA2");
    }
    if (h.contains(QLatin1String("vulkan"))) {
        return QStringLiteral("Vulkan");
    }
    return hwdec;
}

QString shortVideoCodec(const QString &raw) {
    if (raw.isEmpty()) {
        return {};
    }
    const QString first = raw.section(QLatin1Char(' '), 0, 0).toUpper();
    if (first == QLatin1String("H264")) {
        return QStringLiteral("H.264");
    }
    if (first == QLatin1String("HEVC") || first == QLatin1String("H265")) {
        return QStringLiteral("HEVC");
    }
    return first;
}

QString formatSampleRate(int hz) {
    if (hz <= 0) {
        return {};
    }
    const double khz = static_cast<double>(hz) / 1000.0;
    if (std::abs(khz - std::round(khz)) < 0.01) {
        return QStringLiteral("%1 kHz").arg(static_cast<int>(std::round(khz)));
    }
    return QStringLiteral("%1 kHz").arg(QString::number(khz, 'f', 1));
}

QString bitDepthForLossless(const QString &codec, const QString &sampleFmt) {
    const QString c = codec.toLower();
    const bool isLossless = c == QLatin1String("flac")
        || c == QLatin1String("alac")
        || c == QLatin1String("wavpack")
        || c == QLatin1String("ape")
        || c == QLatin1String("tta")
        || c.startsWith(QLatin1String("pcm"));
    if (!isLossless) {
        return {};
    }
    const QString f = sampleFmt.toLower();
    if (f.startsWith(QLatin1String("s16"))) {
        return QStringLiteral("16-bit");
    }
    if (f.startsWith(QLatin1String("s24")) || c.contains(QLatin1String("24"))) {
        return QStringLiteral("24-bit");
    }
    if (f.startsWith(QLatin1String("s32"))) {
        return QStringLiteral("32-bit");
    }
    return {};
}

QString humanizeChannels(int count, const QString &layout) {
    if (count == 1 || layout == QLatin1String("mono")) {
        return QStringLiteral("Mono");
    }
    if (count == 2 || layout == QLatin1String("stereo")) {
        return QStringLiteral("Stereo");
    }
    if (!layout.isEmpty()) {
        return layout;
    }
    if (count > 2) {
        return QStringLiteral("%1ch").arg(count);
    }
    return {};
}

} // namespace

PlayerEngine::PlayerEngine(AppSettings *settings, QObject *parent)
    : QObject(parent),
      settings_(settings) {
    if (settings_) {
        volume_ = settings_->volume();
        muted_ = settings_->muted();
        loopMode_ = settings_->loopMode();
        replayGainMode_ = settings_->replayGainMode();
    }

    mpv_ = mpv_create();
    if (!mpv_) {
        throw std::runtime_error("Failed to create mpv instance");
    }

    mpv_set_option_string(mpv_, "vo", "libmpv");
    mpv_set_option_string(mpv_, "hwdec", "auto-safe");
    // Recommended by mpv/render.h when rendering with MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME = 0.
    mpv_set_option_string(mpv_, "video-timing-offset", "0");
    mpv_set_option_string(mpv_, "keep-open", "yes");
    mpv_set_option_string(mpv_, "audio-display", "embedded-first");
    mpv_set_option_string(mpv_, "gapless-audio", "weak");
    mpv_set_option_string(mpv_, "osd-level", "0");
    mpv_set_option_string(mpv_, "terminal", "no");
    mpv_set_option_string(mpv_, "input-default-bindings", "no");
    mpv_set_option_string(mpv_, "input-vo-keyboard", "no");
    mpv_set_option_string(mpv_, "volume-max", "130");
    mpv_set_option_string(mpv_, "audio-client-name", "Lekteur");
    mpv_set_option_string(mpv_, "screenshot-format", "png");
    mpv_set_option_string(mpv_, "screenshot-template", "lekteur-%F-%wH-%wM-%wS");
    mpv_set_option_string(mpv_, "volume", QByteArray::number(volume_, 'f', 1).constData());
    mpv_set_option_string(mpv_, "mute", muted_ ? "yes" : "no");

    if (mpv_initialize(mpv_) < 0) {
        mpv_terminate_destroy(mpv_);
        mpv_ = nullptr;
        throw std::runtime_error("Failed to initialize mpv");
    }

    applyLoopModeToMpv();
    applyReplayGainToMpv();
    applyPreferencesToMpv();

    if (settings_) {
        connect(settings_, &AppSettings::hwdecEnabledChanged, this, &PlayerEngine::applyPreferencesToMpv);
        connect(settings_, &AppSettings::preferredAudioLangChanged, this, &PlayerEngine::applyPreferencesToMpv);
        connect(settings_, &AppSettings::preferredSubLangChanged, this, &PlayerEngine::applyPreferencesToMpv);
        connect(settings_, &AppSettings::screenshotDirectoryChanged, this, &PlayerEngine::applyPreferencesToMpv);
    }

    mpv_observe_property(mpv_, PropPause, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, PropTimePos, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropDuration, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropVolume, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropMute, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, PropSpeed, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropMediaTitle, "media-title", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropFilename, "filename", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropPath, "path", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropMetadata, "metadata", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropTrackList, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropChapterList, "chapter-list", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropChapter, "chapter", MPV_FORMAT_INT64);
    mpv_observe_property(mpv_, PropPlaylist, "playlist", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropPlaylistPos, "playlist-pos", MPV_FORMAT_INT64);
    mpv_observe_property(mpv_, PropIdleActive, "idle-active", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, PropEofReached, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv_, PropVideoCodec, "video-codec", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropHwdecCurrent, "hwdec-current", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropVideoParams, "video-params", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropContainerFps, "container-fps", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropAudioCodecName, "audio-codec-name", MPV_FORMAT_STRING);
    mpv_observe_property(mpv_, PropAudioParams, "audio-params", MPV_FORMAT_NODE);
    mpv_observe_property(mpv_, PropAudioBitrate, "audio-bitrate", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropAudioDelay, "audio-delay", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropSubDelay, "sub-delay", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv_, PropSubScale, "sub-scale", MPV_FORMAT_DOUBLE);

    mpv_set_wakeup_callback(mpv_, &PlayerEngine::wakeupCallback, this);
}

PlayerEngine::~PlayerEngine() {
    persistCurrentPosition(true);
    sleepInhibitor_.setInhibited(false);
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
    case MPV_EVENT_START_FILE:
        persistCurrentPosition(true);
        lastSavedPos_ = -1.0;
        break;
    case MPV_EVENT_FILE_LOADED:
        applyResumeForLoadedFile();
        break;
    case MPV_EVENT_END_FILE: {
        const auto *endFile = static_cast<const mpv_event_end_file *>(event->data);
        if (endFile && endFile->reason == MPV_END_FILE_REASON_EOF) {
            if (settings_ && !currentPath_.isEmpty()) {
                settings_->clearResumePosition(currentPath_);
                settings_->flush();
            }
        } else if (endFile && endFile->reason == MPV_END_FILE_REASON_ERROR) {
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
            updateSleepInhibition();
            if (paused_) {
                persistCurrentPosition(true);
            }
        }
    } else if (std::strcmp(prop->name, "time-pos") == 0) {
        const double val = (prop->format == MPV_FORMAT_DOUBLE) ? *static_cast<double *>(prop->data) : 0.0;
        if (std::abs(position_ - val) > 0.02 || val == 0.0) {
            position_ = std::max(0.0, val);
            emit positionChanged();
            if (lastSavedPos_ < 0.0 || std::abs(position_ - lastSavedPos_) >= 10.0) {
                persistCurrentPosition(false);
            }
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
            if (settings_) {
                settings_->setVolume(volume_);
            }
            emit volumeChanged();
        }
    } else if (std::strcmp(prop->name, "mute") == 0 && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (muted_ != val) {
            muted_ = val;
            if (settings_) {
                settings_->setMuted(muted_);
            }
            emit mutedChanged();
        }
    } else if (std::strcmp(prop->name, "speed") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(speed_ - val) > 0.005) {
            speed_ = val;
            emit speedChanged();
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
    } else if (std::strcmp(prop->name, "path") == 0) {
        currentPath_ = (prop->format == MPV_FORMAT_STRING && *static_cast<char **>(prop->data))
            ? QString::fromUtf8(*static_cast<char **>(prop->data))
            : QString{};
    } else if (std::strcmp(prop->name, "metadata") == 0) {
        parseMetadata(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "track-list") == 0) {
        parseTrackList(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "chapter-list") == 0) {
        parseChapterList(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "chapter") == 0) {
        const int val = (prop->format == MPV_FORMAT_INT64)
            ? static_cast<int>(*static_cast<int64_t *>(prop->data))
            : -1;
        if (currentChapter_ != val) {
            currentChapter_ = val;
            emit currentChapterChanged();
        }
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
            currentPath_.clear();
            mediaTitle_.clear();
            artist_.clear();
            album_.clear();
            audioTracks_.clear();
            subtitleTracks_.clear();
            audioTrackCount_ = 0;
            subtitleTrackCount_ = 0;
            currentAudioTrackId_ = 0;
            currentSubtitleTrackId_ = 0;
            chapters_.clear();
            currentChapter_ = -1;
            videoCodec_.clear();
            hwdecCurrent_.clear();
            videoWidth_ = 0;
            videoHeight_ = 0;
            containerFps_ = 0.0;
            isHdr_ = false;
            audioCodec_.clear();
            audioSampleRate_ = 0;
            audioChannelCount_ = 0;
            audioChannels_.clear();
            audioSampleFormat_.clear();
            audioBitrate_ = 0.0;
            rebuildFormatBadges();
            emit positionChanged();
            emit durationChanged();
            emit mediaModeChanged();
            emit metadataChanged();
            emit tracksChanged();
            emit chaptersChanged();
            emit currentChapterChanged();
        }
        updateSleepInhibition();
    } else if (std::strcmp(prop->name, "eof-reached") == 0 && prop->format == MPV_FORMAT_FLAG) {
        const bool val = *static_cast<int *>(prop->data) != 0;
        if (eofReached_ != val) {
            eofReached_ = val;
            if (eofReached_ && settings_ && !currentPath_.isEmpty()) {
                settings_->clearResumePosition(currentPath_);
                settings_->flush();
            }
            updateSleepInhibition();
        }
    } else if (std::strcmp(prop->name, "video-codec") == 0) {
        videoCodec_ = (prop->format == MPV_FORMAT_STRING && *static_cast<char **>(prop->data))
            ? QString::fromUtf8(*static_cast<char **>(prop->data))
            : QString{};
        rebuildFormatBadges();
    } else if (std::strcmp(prop->name, "hwdec-current") == 0) {
        hwdecCurrent_ = (prop->format == MPV_FORMAT_STRING && *static_cast<char **>(prop->data))
            ? QString::fromUtf8(*static_cast<char **>(prop->data))
            : QString{};
        rebuildFormatBadges();
    } else if (std::strcmp(prop->name, "video-params") == 0) {
        parseVideoParams(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "container-fps") == 0) {
        containerFps_ = (prop->format == MPV_FORMAT_DOUBLE) ? *static_cast<double *>(prop->data) : 0.0;
        rebuildFormatBadges();
    } else if (std::strcmp(prop->name, "audio-codec-name") == 0) {
        audioCodec_ = (prop->format == MPV_FORMAT_STRING && *static_cast<char **>(prop->data))
            ? QString::fromUtf8(*static_cast<char **>(prop->data))
            : QString{};
        rebuildFormatBadges();
    } else if (std::strcmp(prop->name, "audio-params") == 0) {
        parseAudioParams(prop->format == MPV_FORMAT_NODE ? static_cast<const mpv_node *>(prop->data) : nullptr);
    } else if (std::strcmp(prop->name, "audio-bitrate") == 0) {
        audioBitrate_ = (prop->format == MPV_FORMAT_DOUBLE) ? *static_cast<double *>(prop->data) : 0.0;
        rebuildFormatBadges();
    } else if (std::strcmp(prop->name, "audio-delay") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(audioDelay_ - val) > 0.001) {
            audioDelay_ = val;
            emit syncChanged();
        }
    } else if (std::strcmp(prop->name, "sub-delay") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(subDelay_ - val) > 0.001) {
            subDelay_ = val;
            emit syncChanged();
        }
    } else if (std::strcmp(prop->name, "sub-scale") == 0 && prop->format == MPV_FORMAT_DOUBLE) {
        const double val = *static_cast<double *>(prop->data);
        if (std::abs(subScale_ - val) > 0.005) {
            subScale_ = val;
            emit syncChanged();
        }
    }
}

void PlayerEngine::parseTrackList(const mpv_node *node) {
    bool foundVideo = false;
    bool foundAlbumArt = false;
    QVariantList nextAudioTracks;
    QVariantList nextSubtitleTracks;
    int activeAudioId = 0;
    int activeSubId = 0;

    if (node && node->format == MPV_FORMAT_NODE_ARRAY && node->u.list) {
        for (int i = 0; i < node->u.list->num; ++i) {
            const mpv_node &track = node->u.list->values[i];
            if (track.format != MPV_FORMAT_NODE_MAP || !track.u.list) {
                continue;
            }
            QString type;
            QString title;
            QString lang;
            QString codec;
            int id = 0;
            bool selected = false;
            bool external = false;
            bool isAlbumArt = false;

            for (int j = 0; j < track.u.list->num; ++j) {
                const char *key = track.u.list->keys[j];
                const mpv_node &val = track.u.list->values[j];
                if (std::strcmp(key, "type") == 0) {
                    type = nodeToString(val);
                } else if (std::strcmp(key, "id") == 0) {
                    id = static_cast<int>(nodeToInt(val));
                } else if (std::strcmp(key, "title") == 0) {
                    title = nodeToString(val);
                } else if (std::strcmp(key, "lang") == 0) {
                    lang = nodeToString(val);
                } else if (std::strcmp(key, "codec") == 0) {
                    codec = nodeToString(val);
                } else if (std::strcmp(key, "selected") == 0) {
                    selected = nodeToBool(val);
                } else if (std::strcmp(key, "external") == 0) {
                    external = nodeToBool(val);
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
                if (selected) {
                    activeAudioId = id;
                }
                nextAudioTracks.push_back(QVariantMap{
                    {QStringLiteral("id"), id},
                    {QStringLiteral("label"), formatTrackLabel(id, title, lang, codec, external)},
                    {QStringLiteral("lang"), lang},
                    {QStringLiteral("codec"), codec},
                    {QStringLiteral("title"), title},
                    {QStringLiteral("selected"), selected},
                    {QStringLiteral("external"), external},
                });
            } else if (type == QLatin1String("sub")) {
                if (selected) {
                    activeSubId = id;
                }
                nextSubtitleTracks.push_back(QVariantMap{
                    {QStringLiteral("id"), id},
                    {QStringLiteral("label"), formatTrackLabel(id, title, lang, codec, external)},
                    {QStringLiteral("lang"), lang},
                    {QStringLiteral("codec"), codec},
                    {QStringLiteral("title"), title},
                    {QStringLiteral("selected"), selected},
                    {QStringLiteral("external"), external},
                });
            }
        }
    }

    const bool prevAudioOnly = isAudioOnly();
    const bool modeChanged = (hasVideo_ != foundVideo) || (hasAlbumArt_ != foundAlbumArt);
    hasVideo_ = foundVideo;
    hasAlbumArt_ = foundAlbumArt;

    audioTracks_ = std::move(nextAudioTracks);
    subtitleTracks_ = std::move(nextSubtitleTracks);
    audioTrackCount_ = static_cast<int>(audioTracks_.size());
    subtitleTrackCount_ = static_cast<int>(subtitleTracks_.size());
    currentAudioTrackId_ = activeAudioId;
    currentSubtitleTrackId_ = activeSubId;

    if (modeChanged || prevAudioOnly != isAudioOnly()) {
        emit mediaModeChanged();
        updateSleepInhibition();
        rebuildFormatBadges();
    }
    emit tracksChanged();
}

void PlayerEngine::parseChapterList(const mpv_node *node) {
    QVariantList nextChapters;
    if (node && node->format == MPV_FORMAT_NODE_ARRAY && node->u.list) {
        nextChapters.reserve(node->u.list->num);
        for (int i = 0; i < node->u.list->num; ++i) {
            const mpv_node &ch = node->u.list->values[i];
            if (ch.format != MPV_FORMAT_NODE_MAP || !ch.u.list) {
                continue;
            }
            QString title;
            double time = 0.0;
            for (int j = 0; j < ch.u.list->num; ++j) {
                const char *key = ch.u.list->keys[j];
                const mpv_node &val = ch.u.list->values[j];
                if (std::strcmp(key, "title") == 0) {
                    title = nodeToString(val);
                } else if (std::strcmp(key, "time") == 0) {
                    time = nodeToDouble(val);
                }
            }
            if (title.isEmpty()) {
                title = QStringLiteral("Chapter %1").arg(i + 1);
            }
            nextChapters.push_back(QVariantMap{
                {QStringLiteral("index"), i},
                {QStringLiteral("title"), title},
                {QStringLiteral("time"), std::max(0.0, time)},
            });
        }
    }
    chapters_ = std::move(nextChapters);
    emit chaptersChanged();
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

void PlayerEngine::parseVideoParams(const mpv_node *node) {
    int w = 0;
    int h = 0;
    bool hdr = false;
    if (node && node->format == MPV_FORMAT_NODE_MAP && node->u.list) {
        for (int i = 0; i < node->u.list->num; ++i) {
            const char *key = node->u.list->keys[i];
            const mpv_node &val = node->u.list->values[i];
            if (std::strcmp(key, "w") == 0) {
                w = static_cast<int>(nodeToInt(val));
            } else if (std::strcmp(key, "h") == 0) {
                h = static_cast<int>(nodeToInt(val));
            } else if (std::strcmp(key, "gamma") == 0) {
                const QString g = nodeToString(val).toLower();
                if (g == QLatin1String("pq") || g == QLatin1String("hlg")) {
                    hdr = true;
                }
            }
        }
    }
    videoWidth_ = w;
    videoHeight_ = h;
    isHdr_ = hdr;
    rebuildFormatBadges();
}

void PlayerEngine::parseAudioParams(const mpv_node *node) {
    int rate = 0;
    int chCount = 0;
    QString chLayout;
    QString fmt;
    if (node && node->format == MPV_FORMAT_NODE_MAP && node->u.list) {
        for (int i = 0; i < node->u.list->num; ++i) {
            const char *key = node->u.list->keys[i];
            const mpv_node &val = node->u.list->values[i];
            if (std::strcmp(key, "samplerate") == 0) {
                rate = static_cast<int>(nodeToInt(val));
            } else if (std::strcmp(key, "channel-count") == 0) {
                chCount = static_cast<int>(nodeToInt(val));
            } else if (std::strcmp(key, "channels") == 0) {
                chLayout = nodeToString(val);
            } else if (std::strcmp(key, "format") == 0) {
                fmt = nodeToString(val);
            }
        }
    }
    audioSampleRate_ = rate;
    audioChannelCount_ = chCount;
    audioChannels_ = chLayout;
    audioSampleFormat_ = fmt;
    rebuildFormatBadges();
}

void PlayerEngine::rebuildFormatBadges() {
    QStringList vParts;
    if (hasVideo_) {
        const QString codec = shortVideoCodec(videoCodec_);
        if (!codec.isEmpty()) {
            vParts.push_back(codec);
        }
        if (videoWidth_ > 0 && videoHeight_ > 0) {
            QString res = QStringLiteral("%1×%2").arg(videoWidth_).arg(videoHeight_);
            if (isHdr_) {
                res += QStringLiteral(" HDR");
            }
            vParts.push_back(res);
        }
        if (containerFps_ > 0.5) {
            const double rounded = std::round(containerFps_);
            if (std::abs(containerFps_ - rounded) < 0.05) {
                vParts.push_back(QStringLiteral("%1 fps").arg(static_cast<int>(rounded)));
            } else {
                vParts.push_back(QStringLiteral("%1 fps").arg(QString::number(containerFps_, 'f', 2)));
            }
        }
        const QString hw = humanizeHwdec(hwdecCurrent_);
        if (!hw.isEmpty()) {
            vParts.push_back(hw);
        }
    }

    QStringList aParts;
    if (!audioCodec_.isEmpty()) {
        aParts.push_back(audioCodec_.toUpper());
    }
    const QString depth = bitDepthForLossless(audioCodec_, audioSampleFormat_);
    const QString rate = formatSampleRate(audioSampleRate_);
    if (!depth.isEmpty() && !rate.isEmpty()) {
        aParts.push_back(QStringLiteral("%1 / %2").arg(depth, rate));
    } else if (!rate.isEmpty()) {
        aParts.push_back(rate);
    }
    if (depth.isEmpty() && audioBitrate_ >= 1000.0) {
        aParts.push_back(QStringLiteral("%1 kbps").arg(static_cast<int>(std::lround(audioBitrate_ / 1000.0))));
    }
    const QString ch = humanizeChannels(audioChannelCount_, audioChannels_);
    if (!ch.isEmpty()) {
        aParts.push_back(ch);
    }

    const QString nextVideo = vParts.join(QStringLiteral("  •  "));
    const QString nextAudio = aParts.join(QStringLiteral("  •  "));
    const QString nextPrimary = hasVideo_ ? nextVideo : nextAudio;

    if (videoFormatBadge_ != nextVideo || audioFormatBadge_ != nextAudio || formatBadge_ != nextPrimary) {
        videoFormatBadge_ = nextVideo;
        audioFormatBadge_ = nextAudio;
        formatBadge_ = nextPrimary;
        emit formatInfoChanged();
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

void PlayerEngine::openStreamUrl(const QString &rawUrl, bool append) {
    const QString trimmed = rawUrl.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    loadPaths({trimmed}, !append);
    emit osdRequested(append ? QStringLiteral("Added stream to playlist") : QStringLiteral("Opening stream…"), 0.0, false);
}

bool PlayerEngine::isSubtitleUrl(const QUrl &url) const {
    static const QSet<QString> kSubExts = {
        QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"),
        QStringLiteral("vtt"), QStringLiteral("sub"), QStringLiteral("idx"),
        QStringLiteral("sup"), QStringLiteral("mks"), QStringLiteral("lrc"),
    };
    const QString path = url.isLocalFile() ? url.toLocalFile() : url.path();
    const QString ext = QFileInfo(path).suffix().toLower();
    return kSubExts.contains(ext);
}

void PlayerEngine::addSubtitleUrls(const QList<QUrl> &urls) {
    if (!mpv_ || !hasMedia_ || urls.isEmpty()) {
        return;
    }
    QString lastName;
    for (const QUrl &url : urls) {
        const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
        if (path.isEmpty()) {
            continue;
        }
        commandAsync({QStringLiteral("sub-add"), path, QStringLiteral("select")});
        lastName = QFileInfo(path).fileName();
    }
    if (!lastName.isEmpty()) {
        emit osdRequested(QStringLiteral("Loaded subtitle: %1").arg(lastName), 0.0, false);
    }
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

    const QStringList expanded = MediaScanner::expandInputs(paths);
    if (expanded.isEmpty()) {
        emit osdRequested(QStringLiteral("No supported media files found"), 0.0, false);
        return;
    }

    if (!renderReady_) {
        if (replaceExisting) {
            pendingPaths_ = expanded;
            pendingReplace_ = true;
        } else {
            pendingPaths_.append(expanded);
        }
        return;
    }

    if (replaceExisting && shuffleEnabled_) {
        shuffleEnabled_ = false;
        emit shuffleChanged();
    }

    const bool shouldReplaceFirst = replaceExisting || !hasMedia_;
    for (int i = 0; i < expanded.size(); ++i) {
        const QString mode = (i == 0 && shouldReplaceFirst)
            ? QStringLiteral("replace")
            : QStringLiteral("append-play");
        commandAsync({QStringLiteral("loadfile"), expanded[i], mode});
    }

    int unpause = 0;
    mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &unpause);
}

void PlayerEngine::playIndex(int index) {
    if (!mpv_ || index < 0) {
        return;
    }
    persistCurrentPosition(true);
    int64_t pos = index;
    mpv_set_property_async(mpv_, 0, "playlist-pos", MPV_FORMAT_INT64, &pos);
    int unpause = 0;
    mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &unpause);
}

void PlayerEngine::moveIndex(int from, int to) {
    const int count = playlistModel_.totalCount();
    if (!mpv_ || from == to || from < 0 || to < 0 || from >= count || to >= count) {
        return;
    }
    // mpv's playlist-move inserts index1 before index2, so moving down requires to + 1.
    const int mpvTarget = (from < to) ? (to + 1) : to;
    commandAsync({QStringLiteral("playlist-move"), QString::number(from), QString::number(mpvTarget)});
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
    persistCurrentPosition(true);
    if (shuffleEnabled_) {
        shuffleEnabled_ = false;
        emit shuffleChanged();
    }
    commandAsync({QStringLiteral("stop")});
    commandAsync({QStringLiteral("playlist-clear")});
}

bool PlayerEngine::savePlaylistToUrl(const QUrl &url) {
    QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    if (path.isEmpty()) {
        return false;
    }
    if (!path.endsWith(QStringLiteral(".m3u8"), Qt::CaseInsensitive)
        && !path.endsWith(QStringLiteral(".m3u"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".m3u8");
    }
    const bool ok = MediaScanner::saveM3u8Playlist(path, playlistModel_.items());
    if (ok) {
        emit osdRequested(QStringLiteral("Saved playlist: %1").arg(QFileInfo(path).fileName()), 0.0, false);
    } else {
        emit osdRequested(QStringLiteral("Failed to save playlist"), 0.0, false);
    }
    return ok;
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
    persistCurrentPosition(true);
    commandAsync({QStringLiteral("stop")});
}

void PlayerEngine::next() {
    if (!mpv_) {
        return;
    }
    persistCurrentPosition(true);
    commandAsync({QStringLiteral("playlist-next"), QStringLiteral("weak")});
}

void PlayerEngine::previous() {
    if (!mpv_) {
        return;
    }
    persistCurrentPosition(true);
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
    const double target = std::clamp(
        position_ + seconds,
        0.0,
        duration_ > 0.0 ? duration_ : std::max(0.0, position_ + seconds));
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

void PlayerEngine::setSpeed(double speed, bool showOsd) {
    if (!mpv_) {
        return;
    }
    double clamped = std::clamp(speed, 0.25, 4.0);
    mpv_set_property_async(mpv_, 0, "speed", MPV_FORMAT_DOUBLE, &clamped);
    if (showOsd) {
        emit osdRequested(formatSpeedText(clamped), 0.0, false);
    }
}

void PlayerEngine::stepSpeed(int direction) {
    if (direction == 0) {
        return;
    }
    double target = speed_;
    if (direction > 0) {
        target = kSpeedSteps.back();
        for (double step : kSpeedSteps) {
            if (step > speed_ + 0.01) {
                target = step;
                break;
            }
        }
    } else {
        target = kSpeedSteps.front();
        for (auto it = kSpeedSteps.rbegin(); it != kSpeedSteps.rend(); ++it) {
            if (*it < speed_ - 0.01) {
                target = *it;
                break;
            }
        }
    }
    setSpeed(target, true);
}

void PlayerEngine::resetSpeed() {
    setSpeed(1.0, true);
}

void PlayerEngine::applyLoopModeToMpv() {
    if (!mpv_) {
        return;
    }
    const char *loopFile = (loopMode_ == LoopTrack) ? "inf" : "no";
    const char *loopPlaylist = (loopMode_ == LoopPlaylist) ? "inf" : "no";
    mpv_set_property_string(mpv_, "loop-file", loopFile);
    mpv_set_property_string(mpv_, "loop-playlist", loopPlaylist);
}

void PlayerEngine::setLoopMode(int mode, bool showOsd) {
    const int clamped = std::clamp(mode, static_cast<int>(LoopOff), static_cast<int>(LoopPlaylist));
    if (loopMode_ != clamped) {
        loopMode_ = clamped;
        applyLoopModeToMpv();
        if (settings_) {
            settings_->setLoopMode(loopMode_);
        }
        emit loopModeChanged();
    }
    if (showOsd) {
        QString label;
        switch (loopMode_) {
        case LoopTrack:
            label = QStringLiteral("Loop: Track");
            break;
        case LoopPlaylist:
            label = QStringLiteral("Loop: Playlist");
            break;
        default:
            label = QStringLiteral("Loop: Off");
            break;
        }
        emit osdRequested(label, 0.0, false);
    }
}

void PlayerEngine::cycleLoopMode() {
    setLoopMode((loopMode_ + 1) % 3, true);
}

void PlayerEngine::applyReplayGainToMpv() {
    if (!mpv_) {
        return;
    }
    const char *mode = "no";
    if (replayGainMode_ == ReplayGainTrack) {
        mode = "track";
    } else if (replayGainMode_ == ReplayGainAlbum) {
        mode = "album";
    }
    mpv_set_property_string(mpv_, "replaygain", mode);
}

void PlayerEngine::setReplayGainMode(int mode, bool showOsd) {
    const int clamped = std::clamp(mode, static_cast<int>(ReplayGainOff), static_cast<int>(ReplayGainAlbum));
    if (replayGainMode_ != clamped) {
        replayGainMode_ = clamped;
        applyReplayGainToMpv();
        if (settings_) {
            settings_->setReplayGainMode(replayGainMode_);
        }
        emit replayGainModeChanged();
    }
    if (showOsd) {
        QString label;
        switch (replayGainMode_) {
        case ReplayGainTrack:
            label = QStringLiteral("ReplayGain: Track");
            break;
        case ReplayGainAlbum:
            label = QStringLiteral("ReplayGain: Album");
            break;
        default:
            label = QStringLiteral("ReplayGain: Off");
            break;
        }
        emit osdRequested(label, 0.0, false);
    }
}

void PlayerEngine::cycleReplayGainMode() {
    setReplayGainMode((replayGainMode_ + 1) % 3, true);
}

void PlayerEngine::toggleShuffle() {
    if (!mpv_) {
        return;
    }
    shuffleEnabled_ = !shuffleEnabled_;
    commandAsync({shuffleEnabled_ ? QStringLiteral("playlist-shuffle") : QStringLiteral("playlist-unshuffle")});
    emit shuffleChanged();
    emit osdRequested(shuffleEnabled_ ? QStringLiteral("Shuffle: On") : QStringLiteral("Shuffle: Off"), 0.0, false);
}

void PlayerEngine::showMediaInfo() {
    if (!hasMedia_) {
        return;
    }
    QString summary;
    if (!videoFormatBadge_.isEmpty() && !audioFormatBadge_.isEmpty()) {
        summary = videoFormatBadge_ + QStringLiteral("  |  ") + audioFormatBadge_;
    } else if (!videoFormatBadge_.isEmpty()) {
        summary = videoFormatBadge_;
    } else if (!audioFormatBadge_.isEmpty()) {
        summary = audioFormatBadge_;
    } else {
        summary = mediaTitle_;
    }
    emit osdRequested(summary, 0.0, false);
}

void PlayerEngine::selectAudioTrack(int id) {
    if (!mpv_) {
        return;
    }
    if (id <= 0) {
        mpv_set_property_string(mpv_, "aid", "no");
        emit osdRequested(QStringLiteral("Audio: Off"), 0.0, false);
        return;
    }
    int64_t val = id;
    mpv_set_property_async(mpv_, 0, "aid", MPV_FORMAT_INT64, &val);
    QString label = QStringLiteral("Track %1").arg(id);
    for (const QVariant &item : audioTracks_) {
        const QVariantMap map = item.toMap();
        if (map.value(QStringLiteral("id")).toInt() == id) {
            label = map.value(QStringLiteral("label")).toString();
            break;
        }
    }
    emit osdRequested(QStringLiteral("Audio: %1").arg(label), 0.0, false);
}

void PlayerEngine::selectSubtitleTrack(int id) {
    if (!mpv_) {
        return;
    }
    if (id <= 0) {
        mpv_set_property_string(mpv_, "sid", "no");
        emit osdRequested(QStringLiteral("Subtitles: Off"), 0.0, false);
        return;
    }
    int64_t val = id;
    mpv_set_property_async(mpv_, 0, "sid", MPV_FORMAT_INT64, &val);
    QString label = QStringLiteral("Track %1").arg(id);
    for (const QVariant &item : subtitleTracks_) {
        const QVariantMap map = item.toMap();
        if (map.value(QStringLiteral("id")).toInt() == id) {
            label = map.value(QStringLiteral("label")).toString();
            break;
        }
    }
    emit osdRequested(QStringLiteral("Subtitles: %1").arg(label), 0.0, false);
}

void PlayerEngine::cycleAudioTrack() {
    if (audioTracks_.isEmpty()) {
        return;
    }
    int nextIdx = 0;
    for (int i = 0; i < audioTracks_.size(); ++i) {
        if (audioTracks_[i].toMap().value(QStringLiteral("id")).toInt() == currentAudioTrackId_) {
            nextIdx = (i + 1) % audioTracks_.size();
            break;
        }
    }
    selectAudioTrack(audioTracks_[nextIdx].toMap().value(QStringLiteral("id")).toInt());
}

void PlayerEngine::cycleSubtitleTrack() {
    if (subtitleTracks_.isEmpty()) {
        return;
    }
    if (currentSubtitleTrackId_ == 0) {
        selectSubtitleTrack(subtitleTracks_.first().toMap().value(QStringLiteral("id")).toInt());
        return;
    }
    for (int i = 0; i < subtitleTracks_.size(); ++i) {
        if (subtitleTracks_[i].toMap().value(QStringLiteral("id")).toInt() == currentSubtitleTrackId_) {
            if (i + 1 < subtitleTracks_.size()) {
                selectSubtitleTrack(subtitleTracks_[i + 1].toMap().value(QStringLiteral("id")).toInt());
            } else {
                selectSubtitleTrack(0);
            }
            return;
        }
    }
    selectSubtitleTrack(0);
}

void PlayerEngine::nextChapter() {
    if (chapters_.isEmpty()) {
        return;
    }
    const int target = std::min(static_cast<int>(chapters_.size()) - 1, currentChapter_ + 1);
    seekToChapter(target);
}

void PlayerEngine::previousChapter() {
    if (chapters_.isEmpty()) {
        return;
    }
    const int target = std::max(0, currentChapter_ - 1);
    seekToChapter(target);
}

void PlayerEngine::seekToChapter(int index) {
    if (!mpv_ || index < 0 || index >= chapters_.size()) {
        return;
    }
    int64_t ch = index;
    mpv_set_property_async(mpv_, 0, "chapter", MPV_FORMAT_INT64, &ch);
    const QString title = chapters_[index].toMap().value(QStringLiteral("title")).toString();
    emit osdRequested(title, 0.0, false);
}

QString PlayerEngine::chapterTitleAt(double seconds) const {
    if (chapters_.isEmpty()) {
        return {};
    }
    QString title;
    for (const QVariant &item : chapters_) {
        const QVariantMap map = item.toMap();
        if (map.value(QStringLiteral("time")).toDouble() <= seconds + 0.05) {
            title = map.value(QStringLiteral("title")).toString();
        } else {
            break;
        }
    }
    return title;
}

void PlayerEngine::frameStep() {
    if (!mpv_ || !hasVideo_) {
        return;
    }
    commandAsync({QStringLiteral("frame-step")});
    emit osdRequested(QStringLiteral("Frame +1"), 0.0, false);
}

void PlayerEngine::frameBackStep() {
    if (!mpv_ || !hasVideo_) {
        return;
    }
    commandAsync({QStringLiteral("frame-back-step")});
    emit osdRequested(QStringLiteral("Frame -1"), 0.0, false);
}

void PlayerEngine::takeScreenshot() {
    if (!mpv_ || !hasVideo_) {
        return;
    }
    QString dirName = QStringLiteral("Pictures");
    if (settings_ && !settings_->screenshotDirectory().isEmpty()) {
        const QString dir = settings_->screenshotDirectory();
        QDir().mkpath(dir);
        dirName = QFileInfo(dir).fileName();
        if (dirName.isEmpty()) {
            dirName = dir;
        }
    }
    commandAsync({QStringLiteral("screenshot")});
    emit osdRequested(QStringLiteral("Screenshot saved to %1").arg(dirName), 0.0, false);
}

void PlayerEngine::adjustAudioDelay(double deltaSeconds) {
    if (!mpv_ || !hasMedia_) {
        return;
    }
    double next = std::clamp(audioDelay_ + deltaSeconds, -10.0, 10.0);
    if (std::abs(next) < 0.005) {
        next = 0.0;
    }
    audioDelay_ = next;
    mpv_set_property_async(mpv_, 0, "audio-delay", MPV_FORMAT_DOUBLE, &next);
    emit syncChanged();
    const int ms = static_cast<int>(std::lround(next * 1000.0));
    const QString sign = ms > 0 ? QStringLiteral("+") : QStringLiteral("");
    emit osdRequested(QStringLiteral("Audio Delay: %1%2 ms").arg(sign).arg(ms), 0.0, false);
}

void PlayerEngine::resetAudioDelay() {
    if (!mpv_) {
        return;
    }
    double zero = 0.0;
    audioDelay_ = 0.0;
    mpv_set_property_async(mpv_, 0, "audio-delay", MPV_FORMAT_DOUBLE, &zero);
    emit syncChanged();
    emit osdRequested(QStringLiteral("Audio Delay: 0 ms"), 0.0, false);
}

void PlayerEngine::adjustSubDelay(double deltaSeconds) {
    if (!mpv_ || !hasMedia_) {
        return;
    }
    double next = std::clamp(subDelay_ + deltaSeconds, -30.0, 30.0);
    if (std::abs(next) < 0.005) {
        next = 0.0;
    }
    subDelay_ = next;
    mpv_set_property_async(mpv_, 0, "sub-delay", MPV_FORMAT_DOUBLE, &next);
    emit syncChanged();
    const int ms = static_cast<int>(std::lround(next * 1000.0));
    const QString sign = ms > 0 ? QStringLiteral("+") : QStringLiteral("");
    emit osdRequested(QStringLiteral("Subtitle Delay: %1%2 ms").arg(sign).arg(ms), 0.0, false);
}

void PlayerEngine::resetSubDelay() {
    if (!mpv_) {
        return;
    }
    double zero = 0.0;
    subDelay_ = 0.0;
    mpv_set_property_async(mpv_, 0, "sub-delay", MPV_FORMAT_DOUBLE, &zero);
    emit syncChanged();
    emit osdRequested(QStringLiteral("Subtitle Delay: 0 ms"), 0.0, false);
}

void PlayerEngine::adjustSubScale(double delta) {
    if (!mpv_) {
        return;
    }
    double next = std::clamp(subScale_ + delta, 0.4, 3.0);
    subScale_ = next;
    mpv_set_property_async(mpv_, 0, "sub-scale", MPV_FORMAT_DOUBLE, &next);
    emit syncChanged();
    emit osdRequested(QStringLiteral("Subtitle Size: %1%").arg(static_cast<int>(std::lround(next * 100.0))), 0.0, false);
}

void PlayerEngine::resetSubScale() {
    if (!mpv_) {
        return;
    }
    double one = 1.0;
    subScale_ = 1.0;
    mpv_set_property_async(mpv_, 0, "sub-scale", MPV_FORMAT_DOUBLE, &one);
    emit syncChanged();
    emit osdRequested(QStringLiteral("Subtitle Size: 100%"), 0.0, false);
}

void PlayerEngine::setAspectRatio(const QString &ratio) {
    if (!mpv_) {
        return;
    }
    const QString clean = ratio.trimmed().isEmpty() ? QStringLiteral("auto") : ratio.trimmed();
    aspectRatio_ = clean;
    const QByteArray mpvVal = (clean == QLatin1String("auto")) ? QByteArray("-1") : clean.toUtf8();
    mpv_set_property_string(mpv_, "video-aspect-override", mpvVal.constData());
    emit videoTransformChanged();
    emit osdRequested(
        clean == QLatin1String("auto")
            ? QStringLiteral("Aspect Ratio: Auto")
            : QStringLiteral("Aspect Ratio: %1").arg(clean),
        0.0,
        false);
}

void PlayerEngine::cycleAspectRatio() {
    static const QStringList kRatios = {
        QStringLiteral("auto"),
        QStringLiteral("16:9"),
        QStringLiteral("4:3"),
        QStringLiteral("2.35:1"),
    };
    const int idx = kRatios.indexOf(aspectRatio_);
    setAspectRatio(kRatios[(idx + 1) % kRatios.size()]);
}

void PlayerEngine::setVideoRotate(int degrees) {
    if (!mpv_) {
        return;
    }
    const int normalized = ((degrees % 360) + 360) % 360;
    videoRotate_ = normalized;
    const QByteArray val = QByteArray::number(normalized);
    mpv_set_property_string(mpv_, "video-rotate", val.constData());
    emit videoTransformChanged();
    emit osdRequested(QStringLiteral("Rotation: %1°").arg(normalized), 0.0, false);
}

void PlayerEngine::rotateVideo(int deltaDegrees) {
    setVideoRotate(videoRotate_ + deltaDegrees);
}

void PlayerEngine::applyPreferencesToMpv() {
    if (!mpv_ || !settings_) {
        return;
    }
    mpv_set_property_string(mpv_, "hwdec", settings_->hwdecEnabled() ? "auto-safe" : "no");
    mpv_set_property_string(mpv_, "alang", settings_->preferredAudioLang().toUtf8().constData());
    mpv_set_property_string(mpv_, "slang", settings_->preferredSubLang().toUtf8().constData());
    if (!settings_->screenshotDirectory().isEmpty()) {
        mpv_set_property_string(mpv_, "screenshot-directory", settings_->screenshotDirectory().toUtf8().constData());
    }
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

void PlayerEngine::updateSleepInhibition() {
    const bool prev = sleepInhibitor_.isInhibited();
    const bool shouldInhibit = hasMedia_ && hasVideo_ && !paused_ && !eofReached_;
    sleepInhibitor_.setInhibited(shouldInhibit);
    if (sleepInhibitor_.isInhibited() != prev) {
        emit sleepInhibitedChanged();
    }
}

void PlayerEngine::persistCurrentPosition(bool flushToDisk) {
    if (!settings_ || currentPath_.isEmpty()) {
        return;
    }
    if (!eofReached_ && duration_ > 0.0) {
        settings_->saveResumePosition(currentPath_, position_, duration_);
        lastSavedPos_ = position_;
    }
    if (flushToDisk) {
        settings_->flush();
    }
}

void PlayerEngine::applyResumeForLoadedFile() {
    if (!mpv_) {
        return;
    }
    char *rawPath = mpv_get_property_string(mpv_, "path");
    if (!rawPath) {
        return;
    }
    const QString loadedPath = QString::fromUtf8(rawPath);
    mpv_free(rawPath);
    currentPath_ = loadedPath;

    if (!settings_) {
        return;
    }

    settings_->addRecentFile(loadedPath);

    if (!settings_->resumeEnabled()) {
        return;
    }

    const double savedPos = settings_->resumePositionFor(loadedPath);
    if (savedPos <= 0.0) {
        return;
    }

    double dur = 0.0;
    mpv_get_property(mpv_, "duration", MPV_FORMAT_DOUBLE, &dur);
    if (dur > 0.0 && savedPos >= dur - 10.0) {
        settings_->clearResumePosition(loadedPath);
        return;
    }

    commandAsync({QStringLiteral("seek"), QString::number(savedPos, 'f', 3), QStringLiteral("absolute")});
    lastSavedPos_ = savedPos;
    emit osdRequested(QStringLiteral("Resumed at %1").arg(formatTime(savedPos)), 0.0, false);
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
