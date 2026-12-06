#include "ccm/ui/VariantImagePreviewDialog.hpp"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

namespace ccm::ui {

VariantImagePreviewDialog::VariantImagePreviewDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Print preview"));
    setWindowFlag(Qt::Tool, true);
    auto* root = new QVBoxLayout(this);
    imageLabel_ = new QLabel(this);
    imageLabel_->setAlignment(Qt::AlignCenter);
    imageLabel_->setMinimumSize(250, 350);
    caption_ = new QLabel(this);
    caption_->setAlignment(Qt::AlignCenter);
    caption_->setWordWrap(true);
    auto* row = new QHBoxLayout();
    prevButton_ = new QPushButton(QStringLiteral("Previous"), this);
    nextButton_ = new QPushButton(QStringLiteral("Next"), this);
    row->addWidget(prevButton_);
    row->addWidget(nextButton_);
    root->addWidget(imageLabel_);
    root->addWidget(caption_);
    root->addLayout(row);
    connect(prevButton_, &QPushButton::clicked, this, &VariantImagePreviewDialog::previousRequested);
    connect(nextButton_, &QPushButton::clicked, this, &VariantImagePreviewDialog::nextRequested);
    resize(280, 460);
}

void VariantImagePreviewDialog::setCaption(const QString& caption) { caption_->setText(caption); }

void VariantImagePreviewDialog::setImageBytes(std::string_view bytes) {
    QPixmap pixmap;
    pixmap.loadFromData(reinterpret_cast<const uchar*>(bytes.data()),
                        static_cast<uint>(bytes.size()));
    if (!pixmap.isNull()) {
        pixmap = pixmap.scaled(250, 350, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    imageLabel_->setPixmap(pixmap);
}

void VariantImagePreviewDialog::clearImage() { imageLabel_->clear(); }

void VariantImagePreviewDialog::setNavigationEnabled(bool enabled) {
    prevButton_->setEnabled(enabled);
    nextButton_->setEnabled(enabled);
}

void VariantImagePreviewDialog::repositionBesideParent() {
    if (parentWidget() == nullptr) return;
    const QPoint topRight = parentWidget()->mapToGlobal(QPoint(parentWidget()->width(), 0));
    QPoint target = topRight + QPoint(12, 0);
    if (auto* screen = QGuiApplication::screenAt(target)) {
        const QRect area = screen->availableGeometry();
        if (target.x() + width() > area.right()) {
            target.setX(parentWidget()->mapToGlobal(QPoint(0, 0)).x() - width() - 12);
        }
    }
    move(target);
}

}  // namespace ccm::ui
