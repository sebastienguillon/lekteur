#include "MediaScanner.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QStringView>
#include <QTextStream>
#include <QUrl>
#include <algorithm>

namespace MediaScanner {

namespace {

const QSet<QString> &mediaExtensions() {
    static const QSet<QString> kExts = {
        // Video
        QStringLiteral("mp4"), QStringLiteral("m4v"), QStringLiteral("mkv"),
        QStringLiteral("mov"), QStringLiteral("webm"), QStringLiteral("avi"),
        QStringLiteral("wmv"), QStringLiteral("flv"), QStringLiteral("ts"),
        QStringLiteral("m2ts"), QStringLiteral("mts"), QStringLiteral("mpg"),
        QStringLiteral("mpeg"), QStringLiteral("ogv"), QStringLiteral("3gp"),
        QStringLiteral("vob"),
        // Audio
        QStringLiteral("flac"), QStringLiteral("mp3"), QStringLiteral("m4a"),
        QStringLiteral("opus"), QStringLiteral("ogg"), QStringLiteral("oga"),
        QStringLiteral("wav"), QStringLiteral("aac"), QStringLiteral("aiff"),
        QStringLiteral("aif"), QStringLiteral("alac"), QStringLiteral("wma"),
        QStringLiteral("wv"), QStringLiteral("ape"), QStringLiteral("mpc"),
        QStringLiteral("dsf"), QStringLiteral("dff"), QStringLiteral("ac3"),
        QStringLiteral("dts"), QStringLiteral("mka"),
    };
    return kExts;
}

bool isNetworkUrl(const QString &input) {
    return input.contains(QStringLiteral("://")) && !input.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive);
}

// Locale-independent, overflow-safe natural numeric comparator so folder sorting
// behaves identically on macOS, Windows, and Linux (including POSIX/C locales).
int naturalCompare(QStringView a, QStringView b) {
    qsizetype i = 0;
    qsizetype j = 0;
    const qsizetype na = a.size();
    const qsizetype nb = b.size();

    while (i < na && j < nb) {
        if (a[i].isDigit() && b[j].isDigit()) {
            const qsizetype aStart = i;
            const qsizetype bStart = j;
            while (i < na && a[i] == QLatin1Char('0')) {
                ++i;
            }
            while (j < nb && b[j] == QLatin1Char('0')) {
                ++j;
            }
            const qsizetype aNumStart = i;
            const qsizetype bNumStart = j;
            while (i < na && a[i].isDigit()) {
                ++i;
            }
            while (j < nb && b[j].isDigit()) {
                ++j;
            }

            const qsizetype aLen = i - aNumStart;
            const qsizetype bLen = j - bNumStart;
            if (aLen != bLen) {
                return aLen < bLen ? -1 : 1;
            }
            for (qsizetype k = 0; k < aLen; ++k) {
                if (a[aNumStart + k] != b[bNumStart + k]) {
                    return a[aNumStart + k] < b[bNumStart + k] ? -1 : 1;
                }
            }
            const qsizetype aTotal = i - aStart;
            const qsizetype bTotal = j - bStart;
            if (aTotal != bTotal) {
                return aTotal < bTotal ? -1 : 1;
            }
        } else {
            const QChar ca = a[i].toLower();
            const QChar cb = b[j].toLower();
            if (ca != cb) {
                return ca < cb ? -1 : 1;
            }
            ++i;
            ++j;
        }
    }
    if (i < na) {
        return 1;
    }
    if (j < nb) {
        return -1;
    }
    return a.compare(b);
}

void collectDirectory(const QString &dirPath, QStringList &out, QSet<QString> &visitedDirs) {
    const QFileInfo rootInfo(dirPath);
    const QString canonRoot = rootInfo.canonicalFilePath();
    if (canonRoot.isEmpty() || visitedDirs.contains(canonRoot)) {
        return;
    }
    visitedDirs.insert(canonRoot);

    QStringList found;
    QDirIterator it(
        canonRoot,
        QDir::Files | QDir::Readable | QDir::NoDotAndDotDot,
        QDirIterator::Subdirectories);

    while (it.hasNext()) {
        const QString filePath = it.next();
        const QFileInfo fi = it.fileInfo();
        // Skip hidden files or files inside hidden directories (e.g. .git, .Trash).
        const QString rel = QDir(canonRoot).relativeFilePath(filePath);
        const QStringList segments = rel.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        bool hidden = false;
        for (const QString &seg : segments) {
            if (seg.startsWith(QLatin1Char('.'))) {
                hidden = true;
                break;
            }
        }
        if (hidden || fi.isSymLink()) {
            continue;
        }
        if (isSupportedMediaFile(filePath)) {
            found.push_back(filePath);
        }
    }

    std::sort(found.begin(), found.end(), [](const QString &a, const QString &b) {
        return naturalCompare(a, b) < 0;
    });

    out.append(found);
}

void parseM3uFile(const QString &playlistPath, QStringList &out, QSet<QString> &visitedPlaylists, QSet<QString> &visitedDirs) {
    const QFileInfo plInfo(playlistPath);
    const QString canonPl = plInfo.canonicalFilePath();
    if (canonPl.isEmpty() || visitedPlaylists.contains(canonPl)) {
        return;
    }
    visitedPlaylists.insert(canonPl);

    QFile file(canonPl);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    const QDir baseDir = plInfo.absoluteDir();
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        if (isNetworkUrl(line)) {
            out.push_back(line);
            continue;
        }
        QString resolved;
        if (line.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
            resolved = QUrl(line).toLocalFile();
        } else {
            const QFileInfo entryInfo(line);
            resolved = entryInfo.isAbsolute() ? line : baseDir.absoluteFilePath(line);
        }
        const QFileInfo resolvedInfo(resolved);
        if (resolvedInfo.isDir()) {
            collectDirectory(resolved, out, visitedDirs);
        } else if (isPlaylistFile(resolved)) {
            parseM3uFile(resolved, out, visitedPlaylists, visitedDirs);
        } else if (!resolved.isEmpty()) {
            out.push_back(QDir::cleanPath(resolved));
        }
    }
}

} // namespace

bool isSupportedMediaFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return mediaExtensions().contains(ext);
}

bool isPlaylistFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == QLatin1String("m3u") || ext == QLatin1String("m3u8");
}

QStringList expandInputs(const QStringList &rawInputs) {
    QStringList out;
    QSet<QString> visitedDirs;
    QSet<QString> visitedPlaylists;

    for (const QString &input : rawInputs) {
        if (input.isEmpty()) {
            continue;
        }
        if (isNetworkUrl(input)) {
            out.push_back(input);
            continue;
        }
        const QFileInfo fi(input);
        if (fi.isDir()) {
            collectDirectory(fi.absoluteFilePath(), out, visitedDirs);
        } else if (fi.isFile() && isPlaylistFile(fi.absoluteFilePath())) {
            parseM3uFile(fi.absoluteFilePath(), out, visitedPlaylists, visitedDirs);
        } else {
            out.push_back(fi.exists() ? fi.absoluteFilePath() : input);
        }
    }
    return out;
}

bool saveM3u8Playlist(const QString &filePath, const std::vector<PlaylistItem> &items) {
    if (filePath.isEmpty()) {
        return false;
    }
    const QFileInfo targetInfo(filePath);
    const QDir baseDir = targetInfo.absoluteDir();
    const QString basePrefix = baseDir.absolutePath() + QLatin1Char('/');

    QSaveFile out(filePath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    QTextStream stream(&out);
    stream << "#EXTM3U\n";
    for (const PlaylistItem &item : items) {
        if (item.path.isEmpty()) {
            continue;
        }
        if (!item.title.isEmpty()) {
            stream << "#EXTINF:-1," << item.title << '\n';
        }
        if (isNetworkUrl(item.path)) {
            stream << item.path << '\n';
        } else {
            const QString absItem = QFileInfo(item.path).absoluteFilePath();
            if (absItem.startsWith(basePrefix)) {
                stream << baseDir.relativeFilePath(absItem) << '\n';
            } else {
                stream << absItem << '\n';
            }
        }
    }
    stream.flush();
    return out.commit();
}

} // namespace MediaScanner
