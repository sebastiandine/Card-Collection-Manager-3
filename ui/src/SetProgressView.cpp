#include "ccm/ui/SetProgressView.hpp"

#include "ccm/ui/UiText.hpp"

#include <QComboBox>
#include <QSignalBlocker>

#include <algorithm>

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace ccm::ui {

SetProgressView::SetProgressView(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    auto* filters = new QHBoxLayout();
    filter_ = new QComboBox(this);
    second_ = new QComboBox(this);
    secondHost_ = new QWidget(this);
    auto* secondLayout = new QHBoxLayout(secondHost_);
    secondLayout->setContentsMargins(0, 0, 0, 0);
    secondLayout->addWidget(second_);
    filters->addWidget(filter_);
    filters->addWidget(secondHost_);
    filters->addStretch(1);
    root->addLayout(filters);
    secondHost_->hide();

    pages_ = new QStackedWidget(this);
    auto* gridPage = new QWidget(pages_);
    auto* gridLayout = new QVBoxLayout(gridPage);
    empty_ = new QLabel(gridPage);
    empty_->setWordWrap(true);
    tiles_ = new QListWidget(gridPage);
    gridLayout->addWidget(empty_);
    gridLayout->addWidget(tiles_, 1);

    auto* detail = new QWidget(pages_);
    auto* detailLayout = new QVBoxLayout(detail);
    auto* back = new QPushButton(QStringLiteral("Back"), detail);
    checklistTitle_ = new QLabel(detail);
    QFont titleFont = checklistTitle_->font();
    titleFont.setBold(true);
    checklistTitle_->setFont(titleFont);
    checklist_ = new QListWidget(detail);
    detailLayout->addWidget(back);
    detailLayout->addWidget(checklistTitle_);
    detailLayout->addWidget(checklist_, 1);

    pages_->addWidget(gridPage);
    pages_->addWidget(detail);
    root->addWidget(pages_, 1);

    connect(filter_, &QComboBox::currentIndexChanged, this, &SetProgressView::filtersChanged);
    connect(second_, &QComboBox::currentIndexChanged, this, &SetProgressView::filtersChanged);
    connect(tiles_, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) {
        emit rowActivated(tiles_->row(item));
    });
    connect(tiles_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        emit rowActivated(tiles_->row(item));
    });
    connect(back, &QPushButton::clicked, this, [this]() { pages_->setCurrentIndex(0); });
}

namespace {

void fitComboToContents(QComboBox* combo) {
    const QFontMetrics metrics(combo->font());
    int widest = 0;
    for (int index = 0; index < combo->count(); ++index) {
        widest = std::max(widest, metrics.horizontalAdvance(combo->itemText(index)));
    }
    // Arrow button plus frame padding, so "All regions" is not clipped.
    combo->setMinimumWidth(widest + 48);
}

}  // namespace

void SetProgressView::setFilterChoices(const QString& label, const QStringList& choices,
                                       int selected) {
    QSignalBlocker block(filter_);
    filter_->clear();
    filter_->addItem(label);
    filter_->addItems(choices);
    filter_->setCurrentIndex(std::clamp(selected + 1, 0, filter_->count() - 1));
    fitComboToContents(filter_);
}

void SetProgressView::setSecondFilter(const QString& label, const QStringList& choices,
                                      int selected) {
    secondHost_->show();
    QSignalBlocker block(second_);
    second_->clear();
    second_->addItem(label);
    second_->addItems(choices);
    second_->setCurrentIndex(std::clamp(selected + 1, 0, second_->count() - 1));
    fitComboToContents(second_);
}

void SetProgressView::clearSecondFilter() {
    secondHost_->hide();
    QSignalBlocker block(second_);
    second_->clear();
}

void SetProgressView::showMessage(const QString& message) {
    pages_->setCurrentIndex(0);
    tiles_->hide();
    empty_->setText(message);
    empty_->show();
}

void SetProgressView::setRows(const std::vector<ProgressRow>& rows) {
    pages_->setCurrentIndex(0);
    empty_->hide();
    tiles_->show();
    tiles_->clear();
    for (const auto& row : rows) {
        auto* item = new QListWidgetItem(tiles_);
        auto* host = new QWidget(tiles_);
        auto* layout = new QVBoxLayout(host);
        auto* title = new QLabel(qUtf8(row.title), host);
        QFont font = title->font();
        font.setBold(true);
        title->setFont(font);
        auto* counts = new QLabel(qUtf8(row.counts), host);
        auto* bar = new QProgressBar(host);
        bar->setRange(0, 100);
        bar->setValue(row.percent);
        bar->setTextVisible(false);
        bar->setFixedHeight(14);
        layout->addWidget(title);
        layout->addWidget(counts);
        layout->addWidget(bar);
        item->setSizeHint(host->sizeHint());
        tiles_->addItem(item);
        tiles_->setItemWidget(item, host);
    }
}

void SetProgressView::showChecklist(const QString& title, const std::vector<ChecklistRow>& rows) {
    checklistTitle_->setText(title);
    checklist_->clear();
    const QColor ownedGreen(0x2e, 0xa0, 0x43);
    const QColor muted = palette().color(QPalette::PlaceholderText);
    for (const auto& row : rows) {
        const QString mark = row.owned ? QStringLiteral("✓  ") : QStringLiteral("    ");
        auto* item = new QListWidgetItem(mark + qUtf8(row.text), checklist_);
        item->setForeground(row.owned ? ownedGreen : muted);
    }
    pages_->setCurrentIndex(1);
}

int SetProgressView::filterIndex() const { return filter_->currentIndex() - 1; }

int SetProgressView::secondFilterIndex() const { return second_->currentIndex() - 1; }

}  // namespace ccm::ui
