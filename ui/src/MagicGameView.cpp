#include "ccm/ui/MagicGameView.hpp"

#include "ccm/ui/CardEditModalGuard.hpp"
#include "ccm/ui/CardListHost.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/MagicCardEditDialog.hpp"
#include "ccm/ui/MagicCardListPanel.hpp"
#include "ccm/ui/MagicDeckCheckPanel.hpp"
#include "ccm/ui/MagicSelectedCardPanel.hpp"
#include "ccm/ui/SelectedCardHost.hpp"
#include "ccm/ui/UiText.hpp"

#include <QDialog>
#include <QSplitter>

namespace ccm::ui {
namespace {
template <typename TCard>
void normalizeAddedImages(QWidget* parent, CollectionService<TCard>& collection, ImageService& images,
                          Game game, TCard card, std::uint32_t id) {
    card.id = id;
    auto normalized = images.normalizeNamesForPersistedCard(game, card.id, card.set.name, card.name,
                                                            card.images);
    if (!normalized) {
        showMessage(parent, "Card added, but image rename to ID-prefixed format failed: " + normalized.error(),
                    QStringLiteral("Warning"), QMessageBox::Warning);
        return;
    }
    if (normalized.value() == card.images) return;
    card.images = std::move(normalized).value();
    auto updated = collection.update(game, card);
    if (!updated) {
        showMessage(parent, "Card added, but image name normalization failed to persist: " + updated.error(),
                    QStringLiteral("Warning"), QMessageBox::Warning);
    }
}
}  // namespace

MagicGameView::MagicGameView(ConfigService& config, CollectionService<MagicCard>& collection,
                             SetService& sets, ImageService& images, CardPreviewService& cardPreview,
                             IGameModule& module)
    : config_(config),
      collection_(collection),
      sets_(sets),
      images_(images),
      cardPreview_(cardPreview),
      module_(module) {}

void MagicGameView::ensureSetsLoaded() {
    if (attemptedInitialSetLoad_) return;
    attemptedInitialSetLoad_ = true;
    auto cached = sets_.getSets(Game::Magic);
    if (cached && !cached.value().empty()) {
        setsCache_ = std::move(cached).value();
        return;
    }
    auto refreshed = sets_.updateSets(Game::Magic);
    if (refreshed) setsCache_ = std::move(refreshed).value();
}

const std::vector<Set>& MagicGameView::setsForDialog() {
    ensureSetsLoaded();
    if (!setsCache_.empty()) return setsCache_;
    auto loaded = sets_.getSets(Game::Magic);
    if (loaded) setsCache_ = std::move(loaded).value();
    return setsCache_;
}

QWidget* MagicGameView::contentPanel(QWidget* parent) {
    if (content_ != nullptr) return content_;
    content_ = new CollectionChrome(QStringLiteral("Deck Check"), parent);
    list_ = new MagicCardListPanel(content_->cardSplitter());
    selected_ = new MagicSelectedCardPanel(content_->cardSplitter(), images_, cardPreview_);
    content_->cardSplitter()->addWidget(selected_);
    content_->cardSplitter()->addWidget(list_);
    content_->cardSplitter()->setSizes({360, 800});
    deck_ = new MagicDeckCheckPanel(content_->secondPage());
    content_->secondPage()->layout()->addWidget(deck_);
    QObject::connect(list_, &CardListHost::cardSelectionChanged, [this]() {
        if (selected_ && list_) selected_->setCard(list_->selected());
        content_->setEditVisible(list_ == nullptr || list_->selectedCount() <= 1);
    });
    QObject::connect(list_, &CardListHost::cardActivated, [this]() { onEditCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::addRequested, [this]() { onAddCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::editRequested, [this]() { onEditCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::deleteRequested,
            [this]() { onDeleteCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::filterChanged,
            [this](const QString& text) { if (list_) list_->setFilter(toUtf8(text)); });
    QObject::connect(content_, &CollectionChrome::selectionNudged, [this](int delta) { nudgeSelection(delta); });
    return content_;
}

QWidget* MagicGameView::listPanel(QWidget* parent) {
    if (list_ == nullptr) list_ = new MagicCardListPanel(parent);
    return list_;
}

QWidget* MagicGameView::selectedPanel(QWidget* parent) {
    if (selected_ == nullptr) selected_ = new MagicSelectedCardPanel(parent, images_, cardPreview_);
    return selected_;
}

CardListHost* MagicGameView::listHost() const noexcept { return list_; }

SelectedCardHost* MagicGameView::selectedHost() const noexcept { return selected_; }

void MagicGameView::refreshCollection(std::optional<std::uint32_t> selectId) {
    if (content_ == nullptr && list_ == nullptr) return;
    auto loaded = collection_.list(Game::Magic);
    if (!loaded) {
        showMessage(content_, "Failed to load Magic collection: " + loaded.error(),
                    QStringLiteral("Error"), QMessageBox::Critical);
        return;
    }
    auto cards = std::move(loaded).value();
    if (deck_) deck_->setCollection(cards);
    if (list_) {
        list_->setCards(std::move(cards), selectId);
        list_->activateSelection();
        if (selected_) selected_->setCard(list_->selected());
    }
}

void MagicGameView::onAddCard(QWidget* parentWindow) {
    if (cardEditModalIsActive()) {
        showMessage(parentWindow, qUtf8(kCardEditModalBlockedUtf8), QStringLiteral("Add card"));
        return;
    }
    MagicCard fresh;
    fresh.amount = 1;
    fresh.language = Language::English;
    fresh.condition = Condition::NearMint;
    MagicCardEditDialog dialog(parentWindow, images_, sets_, EditMode::Create, fresh, &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    auto added = collection_.add(Game::Magic, dialog.card());
    if (!added) {
        showMessage(parentWindow, "Failed to add card: " + added.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    normalizeAddedImages(parentWindow, collection_, images_, Game::Magic, dialog.card(), added.value());
    refreshCollection(added.value());
}

void MagicGameView::onEditCard(QWidget* parentWindow) {
    if (list_ == nullptr || list_->selectedCount() != 1) {
        showMessage(parentWindow, QStringLiteral("Select a single card to edit."), QStringLiteral("Edit"));
        return;
    }
    auto selected = list_->selected();
    if (!selected) return;
    if (cardEditModalIsActive()) {
        showMessage(parentWindow, qUtf8(kCardEditModalBlockedUtf8), QStringLiteral("Edit"));
        return;
    }
    MagicCardEditDialog dialog(parentWindow, images_, sets_, EditMode::Edit, *selected, &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    auto updated = collection_.update(Game::Magic, dialog.card());
    if (!updated) {
        showMessage(parentWindow, "Failed to update card: " + updated.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    refreshCollection();
}

void MagicGameView::onDeleteCard(QWidget* parentWindow) {
    if (list_ == nullptr) return;
    const auto cards = list_->selectedCards();
    if (cards.empty()) {
        showMessage(parentWindow, QStringLiteral("Select a card first."), QStringLiteral("Delete"));
        return;
    }
    if (!confirmYesNo(parentWindow, deleteCardsConfirmMessage(cards.size(), cards.front().name),
                      QStringLiteral("Confirm"))) {
        return;
    }
    for (const auto& card : cards) {
        auto removed = collection_.remove(Game::Magic, card.id);
        if (!removed) {
            showMessage(parentWindow, "Failed to delete card: " + removed.error(), QStringLiteral("Error"),
                        QMessageBox::Critical);
            refreshCollection();
            return;
        }
    }
    refreshCollection();
}

std::string MagicGameView::onUpdateSets(QWidget* parentWindow) {
    auto updated = sets_.updateSets(Game::Magic);
    if (!updated) {
        showMessage(parentWindow, "Failed to update sets: " + updated.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return "Update failed";
    }
    setsCache_ = updated.value();
    showMessage(parentWindow, "Updated " + std::to_string(updated.value().size()) + " Magic sets.",
                QStringLiteral("Sets updated"));
    return "Magic sets updated.";
}

void MagicGameView::setFilter(std::string_view filter) {
    if (content_) content_->setFilterText(qUtf8(filter));
    if (list_) list_->setFilter(filter);
}

void MagicGameView::nudgeSelection(int delta) {
    if (list_) list_->nudgeSelection(delta);
}

void MagicGameView::applyTheme() {
    if (content_) content_->refreshToolbarIcons();
    if (list_) list_->refreshIconColors();
    if (selected_) selected_->refreshIconColors();
}

}  // namespace ccm::ui
