#include "ccm/ui/ImageViewerDialog.hpp"

#include <algorithm>

#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace ccm::ui {

ImageViewerDialog::ImageViewerDialog(QWidget* parent,
                                     std::vector<std::filesystem::path> imagePaths,
                                     std::size_t startIndex)
    : QDialog(parent), paths_(std::move(imagePaths)), index_(startIndex) {
    setWindowTitle(QStringLiteral("Image"));
    resize(720, 860);
    auto* root = new QVBoxLayout(this);
    imageLabel_ = new QLabel(this);
    imageLabel_->setAlignment(Qt::AlignCenter);
    imageLabel_->setMinimumSize(480, 640);
    caption_ = new QLabel(this);
    caption_->setAlignment(Qt::AlignCenter);
    auto* buttons = new QHBoxLayout();
    prevButton_ = new QPushButton(QStringLiteral("Previous"), this);
    nextButton_ = new QPushButton(QStringLiteral("Next"), this);
    auto* closeButton = new QPushButton(QStringLiteral("Close"), this);
    buttons->addWidget(prevButton_);
    buttons->addWidget(nextButton_);
    buttons->addStretch(1);
    buttons->addWidget(closeButton);
    root->addWidget(imageLabel_, 1);
    root->addWidget(caption_);
    root->addLayout(buttons);
    connect(prevButton_, &QPushButton::clicked, this, [this]() {
        if (index_ > 0) showIndex(index_ - 1);
    });
    connect(nextButton_, &QPushButton::clicked, this, [this]() {
        if (index_ + 1 < paths_.size()) showIndex(index_ + 1);
    });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    if (!paths_.empty()) showIndex(std::min(index_, paths_.size() - 1));
}

void ImageViewerDialog::showIndex(std::size_t index) {
    index_ = index;
    QPixmap pixmap(QString::fromStdWString(paths_[index].wstring()));
    if (!pixmap.isNull()) {
        pixmap = pixmap.scaled(imageLabel_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    imageLabel_->setPixmap(pixmap);
    caption_->setText(QStringLiteral("%1 / %2").arg(index + 1).arg(paths_.size()));
    prevButton_->setEnabled(index_ > 0);
    nextButton_->setEnabled(index_ + 1 < paths_.size());
}

}  // namespace ccm::ui
