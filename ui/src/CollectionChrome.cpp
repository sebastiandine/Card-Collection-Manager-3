#include "ccm/ui/CollectionChrome.hpp"

#include "ccm/ui/SvgIcons.hpp"
#include "ccm/ui/Theme.hpp"

#include <QKeyEvent>
#include <QLineEdit>
#include <QSplitter>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace ccm::ui {
namespace {
constexpr int kToolbarIconPx = 18;

QToolButton* makeToolButton(QWidget* parent, const char* svg, const QString& tip) {
    auto* button = new QToolButton(parent);
    button->setToolTip(tip);
    button->setAutoRaise(true);
    button->setIcon(QIcon(svgIconPixmap(svg, kToolbarIconPx, paletteTextHex().toUtf8().constData())));
    button->setIconSize(QSize(kToolbarIconPx, kToolbarIconPx));
    return button;
}
}  // namespace

CollectionChrome::CollectionChrome(const QString& secondTabTitle, QWidget* parent)
    : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    auto* tabs = new QTabWidget(this);

    auto* cards = new QWidget(tabs);
    auto* cardsLayout = new QVBoxLayout(cards);
    cardsLayout->setContentsMargins(0, 0, 0, 0);
    auto* toolbar = new QHBoxLayout();
    addButton_ = makeToolButton(cards, kSvgToolbarAdd, QStringLiteral("Add Card"));
    editButton_ = makeToolButton(cards, kSvgToolbarEdit, QStringLiteral("Edit"));
    deleteButton_ = makeToolButton(cards, kSvgToolbarDelete, QStringLiteral("Delete"));
    filter_ = new QLineEdit(cards);
    filter_->setPlaceholderText(QStringLiteral("Filter"));
    filter_->setClearButtonEnabled(true);
    filter_->setMinimumWidth(220);
    toolbar->addWidget(addButton_);
    toolbar->addWidget(editButton_);
    toolbar->addWidget(deleteButton_);
    toolbar->addStretch(1);
    toolbar->addWidget(filter_);
    cardsLayout->addLayout(toolbar);

    splitter_ = new QSplitter(Qt::Horizontal, cards);
    splitter_->setChildrenCollapsible(false);
    cardsLayout->addWidget(splitter_, 1);

    secondPage_ = new QWidget(tabs);
    auto* secondLayout = new QVBoxLayout(secondPage_);
    secondLayout->setContentsMargins(0, 0, 0, 0);

    tabs->addTab(cards, QStringLiteral("Single Cards"));
    tabs->addTab(secondPage_, secondTabTitle);
    root->addWidget(tabs);

    connect(addButton_, &QToolButton::clicked, this, &CollectionChrome::addRequested);
    connect(editButton_, &QToolButton::clicked, this, &CollectionChrome::editRequested);
    connect(deleteButton_, &QToolButton::clicked, this, &CollectionChrome::deleteRequested);
    connect(filter_, &QLineEdit::textChanged, this, &CollectionChrome::filterChanged);
    filter_->installEventFilter(this);
}

void CollectionChrome::setEditVisible(bool visible) { editButton_->setVisible(visible); }

void CollectionChrome::setFilterText(const QString& text) {
    if (filter_->text() == text) return;
    filter_->setText(text);
}

QString CollectionChrome::filterText() const { return filter_->text(); }

void CollectionChrome::refreshToolbarIcons() {
    const QByteArray hex = paletteTextHex().toUtf8();
    addButton_->setIcon(QIcon(svgIconPixmap(kSvgToolbarAdd, kToolbarIconPx, hex.constData())));
    editButton_->setIcon(QIcon(svgIconPixmap(kSvgToolbarEdit, kToolbarIconPx, hex.constData())));
    deleteButton_->setIcon(
        QIcon(svgIconPixmap(kSvgToolbarDelete, kToolbarIconPx, hex.constData())));
}

bool CollectionChrome::eventFilter(QObject* watched, QEvent* event) {
    if (watched == filter_ && event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
            emit selectionNudged(key->key() == Qt::Key_Up ? -1 : 1);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

}  // namespace ccm::ui
