#include "ccm/ui/DigiBattle99GameView.hpp"

#include "ccm/games/digibattle99/DigiBattle99SetSource.hpp"
#include "ccm/ui/CardEditModalGuard.hpp"
#include "ccm/ui/CardListHost.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/DigiBattle99CardEditDialog.hpp"
#include "ccm/ui/DigiBattle99CardListPanel.hpp"
#include "ccm/ui/DigiBattle99SelectedCardPanel.hpp"
#include "ccm/ui/DigiBattle99SetCompletionPanel.hpp"
#include "ccm/ui/SelectedCardHost.hpp"
#include "ccm/ui/UiText.hpp"

#include <QDialog>
#include <QSplitter>

namespace ccm::ui {

DigiBattle99GameView::DigiBattle99GameView(ConfigService& config,
                                           CollectionService<DigiBattle99Card>& collection, SetService& sets,
                                           ImageService& images, CardPreviewService& cardPreview,
                                           IGameModule& module, DigiBattle99SetCatalogService& catalogStore)
    : config_(config),
      collection_(collection),
      sets_(sets),
      images_(images),
      cardPreview_(cardPreview),
      module_(module),
      catalogStore_(catalogStore) {}

const std::vector<Set>& DigiBattle99GameView::setsForDialog() {
    if (attemptedInitialSetLoad_) return setsCache_;
    attemptedInitialSetLoad_ = true;
    if (auto cached = sets_.getSets(Game::DigiBattle99); cached && !cached.value().empty()) {
        setsCache_ = std::move(cached).value();
    } else if (auto refreshed = sets_.updateSets(Game::DigiBattle99)) {
        setsCache_ = std::move(refreshed).value();
    }
    return setsCache_;
}

QWidget* DigiBattle99GameView::contentPanel(QWidget* parent) {
    if (content_ != nullptr) return content_;
    content_ = new CollectionChrome(QStringLiteral("Set Completion"), parent);
    list_ = new DigiBattle99CardListPanel(content_->cardSplitter());
    selected_ = new DigiBattle99SelectedCardPanel(content_->cardSplitter(), images_, cardPreview_);
    content_->cardSplitter()->addWidget(selected_);
    content_->cardSplitter()->addWidget(list_);
    content_->cardSplitter()->setSizes({360, 800});
    completion_ = new DigiBattle99SetCompletionPanel(content_->secondPage(), catalogStore_);
    content_->secondPage()->layout()->addWidget(completion_);
    QObject::connect(list_, &CardListHost::cardSelectionChanged, [this]() {
        if (selected_) selected_->setCard(list_->selected());
        content_->setEditVisible(list_->selectedCount() <= 1);
    });
    QObject::connect(list_, &CardListHost::cardActivated, [this]() { onEditCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::addRequested, [this]() { onAddCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::editRequested, [this]() { onEditCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::deleteRequested,
            [this]() { onDeleteCard(content_->window()); });
    QObject::connect(content_, &CollectionChrome::filterChanged,
            [this](const QString& text) { list_->setFilter(toUtf8(text)); });
    QObject::connect(content_, &CollectionChrome::selectionNudged, [this](int delta) { nudgeSelection(delta); });
    return content_;
}

QWidget* DigiBattle99GameView::listPanel(QWidget* parent) {
    if (list_ == nullptr) list_ = new DigiBattle99CardListPanel(parent);
    return list_;
}
QWidget* DigiBattle99GameView::selectedPanel(QWidget* parent) {
    if (selected_ == nullptr) selected_ = new DigiBattle99SelectedCardPanel(parent, images_, cardPreview_);
    return selected_;
}
CardListHost* DigiBattle99GameView::listHost() const noexcept { return list_; }
SelectedCardHost* DigiBattle99GameView::selectedHost() const noexcept { return selected_; }

void DigiBattle99GameView::refreshCollection(std::optional<std::uint32_t> selectId) {
    if (content_ == nullptr && list_ == nullptr) return;
    auto loaded = collection_.list(Game::DigiBattle99);
    if (!loaded) {
        showMessage(content_, "Failed to load Digimon collection: " + loaded.error(),
                    QStringLiteral("Error"), QMessageBox::Critical);
        return;
    }
    auto cards = std::move(loaded).value();
    if (completion_) completion_->setCollection(cards);
    if (list_) {
        list_->setCards(std::move(cards), selectId);
        list_->activateSelection();
        if (selected_) selected_->setCard(list_->selected());
    }
}

void DigiBattle99GameView::onAddCard(QWidget* parentWindow) {
    if (cardEditModalIsActive()) {
        showMessage(parentWindow, qUtf8(kCardEditModalBlockedUtf8), QStringLiteral("Add card"));
        return;
    }
    DigiBattle99Card fresh;
    fresh.amount = 1;
    fresh.language = Language::English;
    fresh.condition = Condition::NearMint;
    DigiBattle99CardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Create, fresh,
                                      &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    auto added = collection_.add(Game::DigiBattle99, dialog.card());
    if (!added) {
        showMessage(parentWindow, "Failed to add card: " + added.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    refreshCollection(added.value());
}

void DigiBattle99GameView::onEditCard(QWidget* parentWindow) {
    if (list_ == nullptr || list_->selectedCount() != 1 || cardEditModalIsActive()) {
        showMessage(parentWindow, QStringLiteral("Select a single card to edit."), QStringLiteral("Edit"));
        return;
    }
    auto selected = list_->selected();
    if (!selected) return;
    DigiBattle99CardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Edit, *selected,
                                      &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    if (auto updated = collection_.update(Game::DigiBattle99, dialog.card()); !updated) {
        showMessage(parentWindow, "Failed to update card: " + updated.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    refreshCollection();
}

void DigiBattle99GameView::onDeleteCard(QWidget* parentWindow) {
    if (list_ == nullptr) return;
    const auto cards = list_->selectedCards();
    if (cards.empty() ||
        !confirmYesNo(parentWindow, deleteCardsConfirmMessage(cards.size(), cards.front().name),
                      QStringLiteral("Confirm"))) {
        if (cards.empty()) showMessage(parentWindow, QStringLiteral("Select a card first."), QStringLiteral("Delete"));
        return;
    }
    for (const auto& card : cards) {
        if (auto removed = collection_.remove(Game::DigiBattle99, card.id); !removed) {
            showMessage(parentWindow, "Failed to delete card: " + removed.error(), QStringLiteral("Error"),
                        QMessageBox::Critical);
            break;
        }
    }
    refreshCollection();
}

std::string DigiBattle99GameView::onUpdateSets(QWidget* parentWindow) {
    auto* source = dynamic_cast<DigiBattle99SetSource*>(&module_.setSource());
    if (source == nullptr) {
        showMessage(parentWindow, QStringLiteral("Digimon Digi-Battle set source unavailable."),
                    QStringLiteral("Error"), QMessageBox::Critical);
        return "Update failed";
    }
    auto both = source->fetchAllWithCatalog();
    if (!both) {
        showMessage(parentWindow, "Failed to update sets: " + both.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return "Update failed";
    }
    if (auto saved = sets_.saveSets(Game::DigiBattle99, both.value().sets); !saved) {
        showMessage(parentWindow, "Failed to save sets: " + saved.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return "Update failed";
    }
    if (auto savedCatalog = catalogStore_.save(both.value().catalog); !savedCatalog) {
        showMessage(parentWindow, "Sets saved, but set catalog failed: " + savedCatalog.error(),
                    QStringLiteral("Warning"), QMessageBox::Warning);
    }
    setsCache_ = both.value().sets;
    if (completion_) {
        completion_->reloadFromStore();
        if (auto loaded = collection_.list(Game::DigiBattle99)) {
            completion_->setCollection(std::move(loaded).value());
        }
    }
    showMessage(parentWindow,
                "Updated " + std::to_string(both.value().sets.size()) + " Digimon (Digi-Battle) sets and " +
                    std::to_string(both.value().catalog.packs.size()) + " set checklists.",
                QStringLiteral("Sets updated"));
    return "Digimon (Digi-Battle) sets updated.";
}

void DigiBattle99GameView::setFilter(std::string_view filter) {
    if (content_) content_->setFilterText(qUtf8(filter));
    if (list_) list_->setFilter(filter);
}
void DigiBattle99GameView::nudgeSelection(int delta) {
    if (list_) list_->nudgeSelection(delta);
}
void DigiBattle99GameView::applyTheme() {
    if (content_) content_->refreshToolbarIcons();
    if (list_) list_->refreshIconColors();
    if (selected_) selected_->refreshIconColors();
}

}  // namespace ccm::ui
