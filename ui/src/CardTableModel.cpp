#include "ccm/ui/CardTableModel.hpp"

#include <QIcon>

namespace ccm::ui {

CardTableModel::CardTableModel(ICardTableSource* source, QObject* parent)
    : QAbstractTableModel(parent), source_(source) {}

void CardTableModel::reload() {
    beginResetModel();
    endResetModel();
}

int CardTableModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid() || source_ == nullptr) return 0;
    return source_->rowCount();
}

int CardTableModel::columnCount(const QModelIndex& parent) const {
    if (parent.isValid() || source_ == nullptr) return 0;
    return source_->columnCount();
}

QVariant CardTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || source_ == nullptr) return {};
    const int row = index.row();
    const int column = index.column();
    if (role == Qt::TextAlignmentRole) {
        return static_cast<int>(source_->columnAlignment(column) | Qt::AlignVCenter);
    }
    if (source_->isIconColumn(column)) {
        if (role == Qt::UserRole) return source_->iconVisible(row, column);
        if (role == Qt::UserRole + 1) return source_->iconPixmap(column, false);
        if (role == Qt::UserRole + 2) return source_->iconPixmap(column, true);
        return {};
    }
    if (role == Qt::DisplayRole) return source_->cellText(row, column);
    return {};
}

QVariant CardTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || source_ == nullptr) return {};
    if (source_->isIconColumn(section)) {
        if (role == Qt::DecorationRole) {
            return QIcon(source_->iconPixmap(section, false));
        }
        if (role == Qt::DisplayRole) return QString();
        return {};
    }
    if (role == Qt::DisplayRole) return source_->headerText(section);
    if (role == Qt::TextAlignmentRole) {
        return static_cast<int>(source_->columnAlignment(section) | Qt::AlignVCenter);
    }
    return {};
}

}  // namespace ccm::ui
