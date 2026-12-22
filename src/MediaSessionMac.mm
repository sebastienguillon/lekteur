#include "MediaSession.h"

#include <QMetaObject>
#include <QPointer>

#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>

namespace {

struct MacMediaSessionState {
    id playToken = nil;
    id pauseToken = nil;
    id toggleToken = nil;
    id nextToken = nil;
    id prevToken = nil;
    id seekToken = nil;
};

} // namespace

void MediaSession::initPlatform() {
    auto *state = new MacMediaSessionState();
    QPointer<PlayerEngine> player = player_;
    MPRemoteCommandCenter *center = [MPRemoteCommandCenter sharedCommandCenter];

    center.playCommand.enabled = YES;
    state->playToken = [center.playCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *) {
        if (!player) {
            return MPRemoteCommandHandlerStatusCommandFailed;
        }
        QMetaObject::invokeMethod(player, [player]() {
            if (player && player->hasMedia() && player->paused()) {
                player->togglePlayPause();
            }
        }, Qt::QueuedConnection);
        return MPRemoteCommandHandlerStatusSuccess;
    }];

    center.pauseCommand.enabled = YES;
    state->pauseToken = [center.pauseCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *) {
        if (!player) {
            return MPRemoteCommandHandlerStatusCommandFailed;
        }
        QMetaObject::invokeMethod(player, [player]() {
            if (player && player->hasMedia() && !player->paused()) {
                player->togglePlayPause();
            }
        }, Qt::QueuedConnection);
        return MPRemoteCommandHandlerStatusSuccess;
    }];

    center.togglePlayPauseCommand.enabled = YES;
    state->toggleToken = [center.togglePlayPauseCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *) {
        if (!player) {
            return MPRemoteCommandHandlerStatusCommandFailed;
        }
        QMetaObject::invokeMethod(player, [player]() {
            if (player) {
                player->togglePlayPause();
            }
        }, Qt::QueuedConnection);
        return MPRemoteCommandHandlerStatusSuccess;
    }];

    center.nextTrackCommand.enabled = YES;
    state->nextToken = [center.nextTrackCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *) {
        if (!player) {
            return MPRemoteCommandHandlerStatusCommandFailed;
        }
        QMetaObject::invokeMethod(player, [player]() {
            if (player) {
                player->next();
            }
        }, Qt::QueuedConnection);
        return MPRemoteCommandHandlerStatusSuccess;
    }];

    center.previousTrackCommand.enabled = YES;
    state->prevToken = [center.previousTrackCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *) {
        if (!player) {
            return MPRemoteCommandHandlerStatusCommandFailed;
        }
        QMetaObject::invokeMethod(player, [player]() {
            if (player) {
                player->previous();
            }
        }, Qt::QueuedConnection);
        return MPRemoteCommandHandlerStatusSuccess;
    }];

    center.changePlaybackPositionCommand.enabled = YES;
    state->seekToken = [center.changePlaybackPositionCommand addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *event) {
        if (!player) {
            return MPRemoteCommandHandlerStatusCommandFailed;
        }
        auto *posEvent = (MPChangePlaybackPositionCommandEvent *)event;
        const double targetSec = posEvent.positionTime;
        QMetaObject::invokeMethod(player, [player, targetSec]() {
            if (player) {
                player->seekAbsolute(targetSec);
            }
        }, Qt::QueuedConnection);
        return MPRemoteCommandHandlerStatusSuccess;
    }];

    platformState_ = state;
}

void MediaSession::shutdownPlatform() {
    auto *state = static_cast<MacMediaSessionState *>(platformState_);
    if (!state) {
        return;
    }

    MPRemoteCommandCenter *center = [MPRemoteCommandCenter sharedCommandCenter];
    if (state->playToken) {
        [center.playCommand removeTarget:state->playToken];
    }
    if (state->pauseToken) {
        [center.pauseCommand removeTarget:state->pauseToken];
    }
    if (state->toggleToken) {
        [center.togglePlayPauseCommand removeTarget:state->toggleToken];
    }
    if (state->nextToken) {
        [center.nextTrackCommand removeTarget:state->nextToken];
    }
    if (state->prevToken) {
        [center.previousTrackCommand removeTarget:state->prevToken];
    }
    if (state->seekToken) {
        [center.changePlaybackPositionCommand removeTarget:state->seekToken];
    }

    MPNowPlayingInfoCenter *infoCenter = [MPNowPlayingInfoCenter defaultCenter];
    infoCenter.nowPlayingInfo = nil;
    infoCenter.playbackState = MPNowPlayingPlaybackStateStopped;

    delete state;
    platformState_ = nullptr;
}

void MediaSession::updatePlatformNowPlaying() {
    MPNowPlayingInfoCenter *infoCenter = [MPNowPlayingInfoCenter defaultCenter];
    if (!player_ || !player_->hasMedia()) {
        infoCenter.nowPlayingInfo = nil;
        infoCenter.playbackState = MPNowPlayingPlaybackStateStopped;
        return;
    }

    NSMutableDictionary *info = [NSMutableDictionary dictionary];
    const QString title = player_->mediaTitle().isEmpty() ? QStringLiteral("Lekteur") : player_->mediaTitle();
    info[MPMediaItemPropertyTitle] = title.toNSString();

    if (!player_->artist().isEmpty()) {
        info[MPMediaItemPropertyArtist] = player_->artist().toNSString();
    }
    if (!player_->album().isEmpty()) {
        info[MPMediaItemPropertyAlbumTitle] = player_->album().toNSString();
    }
    if (player_->duration() > 0.0) {
        info[MPMediaItemPropertyPlaybackDuration] = @(player_->duration());
    }
    info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = @(player_->position());
    info[MPNowPlayingInfoPropertyPlaybackRate] = @(player_->paused() ? 0.0 : player_->speed());
    info[MPNowPlayingInfoPropertyMediaType] = @(player_->hasVideo() ? MPNowPlayingInfoMediaTypeVideo : MPNowPlayingInfoMediaTypeAudio);

    infoCenter.nowPlayingInfo = info;
    infoCenter.playbackState = player_->paused()
        ? MPNowPlayingPlaybackStatePaused
        : MPNowPlayingPlaybackStatePlaying;
}
