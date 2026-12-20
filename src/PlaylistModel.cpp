#include "PlaylistModel.h"

PlaylistModel::PlaylistModel(QObject *parent)
    : QAbstractListModel(parent) {}

int PlaylistModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    if (!filterText_.isEmpty()) {
        return static_cast<int>(visibleIndices_.size());
    }
    return static_cast<int>(items_.size());
}

int PlaylistModel::sourceIndexForRow(int row) const {
    if (!filterText_.isEmpty()) {
        if (row < 0 || row >= static_cast<int>(visibleIndices_.size())) {
            return -1;
        }
        return visibleIndices_[static_cast<std::size_t>(row)];
    }
    if (row < 0 || row >= static_cast<int>(items_.size())) {
        return -1;
    }
    return row;
}

int PlaylistModel::visibleRowForSource(int sourceIndex) const {
    if (sourceIndex < 0 || sourceIndex >= static_cast<int>(items_.size())) {
        return -1;
    }
    if (filterText_.isEmpty()) {
        return sourceIndex;
    }
    for (int i = 0; i < static_cast<int>(visibleIndices_.size()); ++i) {
        if (visibleIndices_[static_cast<std::size_t>(i)] == sourceIndex) {
            return i;
        }
    }
    return -1;
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid()) {
        return {};
    }
    const int srcIdx = sourceIndexForRow(index.row());
    if (srcIdx < 0 || srcIdx >= static_cast<int>(items_.size())) {
        return {};
    }
    const auto &item = items_[static_cast<std::size_t>(srcIdx)];
    switch (role) {
    case TitleRole:
        return item.title;
    case PathRole:
        return item.path;
    case IsCurrentRole:
        return item.isCurrent;
    case SourceIndexRole:
        return srcIdx;
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const {
    return {
        {TitleRole, "title"},
        {PathRole, "path"},
        {IsCurrentRole, "isCurrent"},
        {SourceIndexRole, "sourceIndex"},
    };
}

void PlaylistModel::setFilterText(const QString &text) {
    const QString trimmed = text.trimmed();
    if (filterText_ == trimmed) {
        return;
    }
    beginResetModel();
    filterText_ = trimmed;
    rebuildVisibleIndices();
    endResetModel();
    emit filterTextChanged();
    emit countChanged();
}

void PlaylistModel::rebuildVisibleIndices() {
    visibleIndices_.clear();
    if (filterText_.isEmpty()) {
        return;
    }
    visibleIndices_.reserve(items_.size());
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        const auto &item = items_[static_cast<std::size_t>(i)];
        if (item.title.contains(filterText_, Qt::CaseInsensitive)
            || item.path.contains(filterText_, Qt::CaseInsensitive)) {
            visibleIndices_.push_back(i);
        }
    }
}

void PlaylistModel::setItems(std::vector<PlaylistItem> items) {
    beginResetModel();
    items_ = std::move(items);
    currentIndex_ = -1;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i) {
        if (items_[static_cast<std::size_t>(i)].isCurrent) {
            currentIndex_ = i;
            break;
        }
    }
    rebuildVisibleIndices();
    endResetModel();
    emit countChanged();
}

void PlaylistModel::setCurrentIndex(int index) {
    if (index == currentIndex_) {
        return;
    }
    const int oldIndex = currentIndex_;
    currentIndex_ = index;

    if (oldIndex >= 0 && oldIndex < static_cast<int>(items_.size())) {
        items_[static_cast<std::size_t>(oldIndex)].isCurrent = false;
        const int row = visibleRowForSource(oldIndex);
        if (row >= 0) {
            const QModelIndex idx = this->index(row);
            emit dataChanged(idx, idx, {IsCurrentRole});
        }
    }
    if (currentIndex_ >= 0 && currentIndex_ < static_cast<int>(items_.size())) {
        items_[static_cast<std::size_t>(currentIndex_)].isCurrent = true;
        const int row = visibleRowForSource(currentIndex_);
        if (row >= 0) {
            const QModelIndex idx = this->index(row);
            emit dataChanged(idx, idx, {IsCurrentRole});
        }
    }
}
