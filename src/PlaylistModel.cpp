#include "PlaylistModel.h"

PlaylistModel::PlaylistModel(QObject *parent)
    : QAbstractListModel(parent) {}

int PlaylistModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(items_.size());
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(items_.size())) {
        return {};
    }
    const auto &item = items_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case TitleRole:
        return item.title;
    case PathRole:
        return item.path;
    case IsCurrentRole:
        return item.isCurrent;
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const {
    return {
        {TitleRole, "title"},
        {PathRole, "path"},
        {IsCurrentRole, "isCurrent"},
    };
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
        const QModelIndex idx = this->index(oldIndex);
        emit dataChanged(idx, idx, {IsCurrentRole});
    }
    if (currentIndex_ >= 0 && currentIndex_ < static_cast<int>(items_.size())) {
        items_[static_cast<std::size_t>(currentIndex_)].isCurrent = true;
        const QModelIndex idx = this->index(currentIndex_);
        emit dataChanged(idx, idx, {IsCurrentRole});
    }
}
