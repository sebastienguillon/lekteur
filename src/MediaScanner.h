#pragma once

#include "PlaylistModel.h"

#include <QString>
#include <QStringList>
#include <vector>

namespace MediaScanner {

bool isSupportedMediaFile(const QString &path);
bool isPlaylistFile(const QString &path);

// Expands directories (recursively, natural-sorted) and .m3u/.m3u8 files into
// concrete media paths/URLs while preserving direct files and network streams.
QStringList expandInputs(const QStringList &rawInputs);

// Writes a UTF-8 #EXTM3U playlist atomically via QSaveFile.
bool saveM3u8Playlist(const QString &filePath, const std::vector<PlaylistItem> &items);

} // namespace MediaScanner
