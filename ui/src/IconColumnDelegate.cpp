#include "ccm/ui/IconColumnDelegate.hpp"

#include <QPainter>
#include <QPixmap>

namespace ccm::ui {

void IconColumnDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                               const QModelIndex& index) const {
    QStyleOptionViewItem background = option;
    initStyleOption(&background, index);
    background.text.clear();
    background.icon = QIcon();
    background.features.setFlag(QStyleOptionViewItem::HasDecoration, false);
    QStyledItemDelegate::paint(painter, background, index);

    if (!index.data(Qt::UserRole).toBool()) return;
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const QPixmap pixmap =
        index.data(selected ? Qt::UserRole + 2 : Qt::UserRole + 1).value<QPixmap>();
    if (pixmap.isNull()) return;
    const QRect target =
        QStyle::alignedRect(option.direction, Qt::AlignCenter, pixmap.size(), option.rect);
    painter->drawPixmap(target, pixmap);
}

}  // namespace ccm::ui
