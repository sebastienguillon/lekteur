#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include <vector>

struct PlaylistItem {
    QString path;
    QString title;
    bool isCurrent = false;
};

class PlaylistModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by PlayerEngine")
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterTextChanged)
    Q_PROPERTY(bool isFiltered READ isFiltered NOTIFY filterTextChanged)

public:
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        PathRole,
        IsCurrentRole,
        SourceIndexRole,
    };

    explicit PlaylistModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int totalCount() const { return static_cast<int>(items_.size()); }
    const std::vector<PlaylistItem> &items() const { return items_; }

    QString filterText() const { return filterText_; }
    void setFilterText(const QString &text);
    bool isFiltered() const { return !filterText_.isEmpty(); }

    void setItems(std::vector<PlaylistItem> items);
    void setCurrentIndex(int index);

signals:
    void countChanged();
    void filterTextChanged();

private:
    void rebuildVisibleIndices();
    int sourceIndexForRow(int row) const;
    int visibleRowForSource(int sourceIndex) const;

    std::vector<PlaylistItem> items_;
    std::vector<int> visibleIndices_;
    QString filterText_;
    int currentIndex_ = -1;
};
