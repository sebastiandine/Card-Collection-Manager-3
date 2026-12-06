#include "ccm/ui/YuGiOhGameView.hpp"

#include "ccm/games/yugioh/YuGiOhSetSource.hpp"
#include "ccm/ui/CardEditModalGuard.hpp"
#include "ccm/ui/CardListHost.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/SelectedCardHost.hpp"
#include "ccm/ui/UiText.hpp"
#include "ccm/ui/YuGiOhCardEditDialog.hpp"
#include "ccm/ui/YuGiOhCardListPanel.hpp"
#include "ccm/ui/YuGiOhSelectedCardPanel.hpp"
#include "ccm/ui/YuGiOhSetCompletionPanel.hpp"

#include <QDialog>
#include <QSplitter>

#include <algorithm>

namespace ccm::ui {

YuGiOhGameView::YuGiOhGameView(ConfigService& config, CollectionService<YuGiOhCard>& collection,
                               SetService& sets, ImageService& images, CardPreviewService& cardPreview,
                               IGameModule& module, YuGiOhSetCatalogService& catalogStore)
    : config_(config),
      collection_(collection),
      sets_(sets),
      images_(images),
      cardPreview_(cardPreview),
      module_(module),
      catalogStore_(catalogStore) {}

void YuGiOhGameView::ensureSetsLoaded() {
    if (attemptedInitialSetLoad_) return;
    attemptedInitialSetLoad_ = true;
    auto cached = sets_.getSets(Game::YuGiOh);
    if (cached && !cached.value().empty()) {
        setsCache_ = std::move(cached).value();
        return;
    }
    auto refreshed = sets_.updateSets(Game::YuGiOh);
    if (refreshed) setsCache_ = std::move(refreshed).value();
}

const std::vector<Set>& YuGiOhGameView::setsForDialog() {
    ensureSetsLoaded();
    if (setsCache_.empty()) {
        if (auto loaded = sets_.getSets(Game::YuGiOh)) setsCache_ = std::move(loaded).value();
    }
    return setsCache_;
}

QWidget* YuGiOhGameView::contentPanel(QWidget* parent) {
    if (content_ != nullptr) return content_;
    content_ = new CollectionChrome(QStringLiteral("Set Completion"), parent);
    list_ = new YuGiOhCardListPanel(content_->cardSplitter());
    selected_ = new YuGiOhSelectedCardPanel(content_->cardSplitter(), images_, cardPreview_);
    content_->cardSplitter()->addWidget(selected_);
    content_->cardSplitter()->addWidget(list_);
    content_->cardSplitter()->setSizes({360, 800});
    completion_ = new YuGiOhSetCompletionPanel(content_->secondPage(), catalogStore_);
    content_->secondPage()->layout()->addWidget(completion_);
    QObject::connect(list_, &CardListHost::cardSelectionChanged, [this]() {
        if (selected_ && list_) selected_->setCard(list_->selected());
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

QWidget* YuGiOhGameView::listPanel(QWidget* parent) {
    if (list_ == nullptr) list_ = new YuGiOhCardListPanel(parent);
    return list_;
}
QWidget* YuGiOhGameView::selectedPanel(QWidget* parent) {
    if (selected_ == nullptr) selected_ = new YuGiOhSelectedCardPanel(parent, images_, cardPreview_);
    return selected_;
}
CardListHost* YuGiOhGameView::listHost() const noexcept { return list_; }
SelectedCardHost* YuGiOhGameView::selectedHost() const noexcept { return selected_; }

void YuGiOhGameView::refreshCollection(std::optional<std::uint32_t> selectId) {
    if (content_ == nullptr && list_ == nullptr) return;
    auto loaded = collection_.list(Game::YuGiOh);
    if (!loaded) {
        showMessage(content_, "Failed to load Yu-Gi-Oh! collection: " + loaded.error(),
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

void YuGiOhGameView::onAddCard(QWidget* parentWindow) {
    if (cardEditModalIsActive()) {
        showMessage(parentWindow, qUtf8(kCardEditModalBlockedUtf8), QStringLiteral("Add card"));
        return;
    }
    YuGiOhCard fresh;
    fresh.amount = 1;
    fresh.language = Language::English;
    fresh.condition = Condition::NearMint;
    YuGiOhCardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Create, fresh,
                                &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    auto added = collection_.add(Game::YuGiOh, dialog.card());
    if (!added) {
        showMessage(parentWindow, "Failed to add card: " + added.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    YuGiOhCard persisted = dialog.card();
    persisted.id = added.value();
    const std::string setName = persisted.set.id.empty() ? persisted.set.name : persisted.set.id;
    if (auto normalized = images_.normalizeNamesForPersistedCard(
            Game::YuGiOh, persisted.id, setName, persisted.name, persisted.images)) {
        if (normalized.value() != persisted.images) {
            persisted.images = std::move(normalized).value();
            collection_.update(Game::YuGiOh, persisted);
        }
    }
    refreshCollection(added.value());
}

void YuGiOhGameView::onEditCard(QWidget* parentWindow) {
    if (list_ == nullptr || list_->selectedCount() != 1) {
        showMessage(parentWindow, QStringLiteral("Select a single card to edit."), QStringLiteral("Edit"));
        return;
    }
    auto selected = list_->selected();
    if (!selected || cardEditModalIsActive()) return;
    YuGiOhCardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Edit, *selected,
                                &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    auto updated = collection_.update(Game::YuGiOh, dialog.card());
    if (!updated) {
        showMessage(parentWindow, "Failed to update card: " + updated.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    refreshCollection();
}

void YuGiOhGameView::onDeleteCard(QWidget* parentWindow) {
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
        if (auto removed = collection_.remove(Game::YuGiOh, card.id); !removed) {
            showMessage(parentWindow, "Failed to delete card: " + removed.error(), QStringLiteral("Error"),
                        QMessageBox::Critical);
            refreshCollection();
            return;
        }
    }
    refreshCollection();
}

std::string YuGiOhGameView::onUpdateSets(QWidget* parentWindow) {
    auto* source = dynamic_cast<YuGiOhSetSource*>(&module_.setSource());
    if (source == nullptr) {
        showMessage(parentWindow, QStringLiteral("Yu-Gi-Oh! set source unavailable."),
                    QStringLiteral("Error"), QMessageBox::Critical);
        return "Update failed";
    }
    auto both = source->fetchAllWithCatalog();
    if (!both) {
        showMessage(parentWindow, "Failed to update sets: " + both.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return "Update failed";
    }
    auto savedSets = sets_.saveSets(Game::YuGiOh, both.value().sets);
    if (!savedSets) {
        showMessage(parentWindow, "Failed to save sets: " + savedSets.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return "Update failed";
    }
    if (auto savedCatalog = catalogStore_.save(both.value().catalog); !savedCatalog) {
        showMessage(parentWindow, "Sets saved, but set catalog failed: " + savedCatalog.error(),
                    QStringLiteral("Warning"), QMessageBox::Warning);
    }
    setsCache_ = both.value().sets;
    std::sort(setsCache_.begin(), setsCache_.end(),
              [](const Set& a, const Set& b) { return a.releaseDate < b.releaseDate; });
    if (completion_) {
        completion_->reloadFromStore();
        if (auto loaded = collection_.list(Game::YuGiOh)) completion_->setCollection(std::move(loaded).value());
    }
    showMessage(parentWindow,
                "Updated " + std::to_string(both.value().sets.size()) + " Yu-Gi-Oh! sets and " +
                    std::to_string(both.value().catalog.packs.size()) + " set checklists.",
                QStringLiteral("Sets updated"));
    return "Yu-Gi-Oh! sets updated.";
}

void YuGiOhGameView::setFilter(std::string_view filter) {
    if (content_) content_->setFilterText(qUtf8(filter));
    if (list_) list_->setFilter(filter);
}
void YuGiOhGameView::nudgeSelection(int delta) {
    if (list_) list_->nudgeSelection(delta);
}
void YuGiOhGameView::applyTheme() {
    if (content_) content_->refreshToolbarIcons();
    if (list_) list_->refreshIconColors();
    if (selected_) selected_->refreshIconColors();
}

}  // namespace ccm::ui
