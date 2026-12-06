#include "ccm/ui/SwitchCtrl.hpp"

#include <QPaintEvent>
#include <QPainter>
#include <QPalette>

namespace ccm::ui {

SwitchCtrl::SwitchCtrl(QWidget* parent) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize SwitchCtrl::sizeHint() const { return QSize(40, 22); }

void SwitchCtrl::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QPalette pal = palette();
    const QRect track = rect().adjusted(1, 1, -1, -1);
    const QColor fill = isChecked() ? pal.color(QPalette::Highlight)
                                    : pal.color(QPalette::Mid);
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    painter.drawRoundedRect(track, track.height() / 2.0, track.height() / 2.0);

    const int diameter = track.height() - 4;
    const int x = isChecked() ? track.right() - diameter - 2 : track.left() + 2;
    painter.setBrush(pal.color(QPalette::HighlightedText));
    painter.drawEllipse(QRect(x, track.top() + 2, diameter, diameter));
}

}  // namespace ccm::ui
