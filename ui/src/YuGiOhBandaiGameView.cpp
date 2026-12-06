#include "ccm/ui/YuGiOhBandaiGameView.hpp"

#include "ccm/games/yugiohbandai/YuGiOhBandaiSetSource.hpp"
#include "ccm/ui/CardEditModalGuard.hpp"
#include "ccm/ui/CardListHost.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/SelectedCardHost.hpp"
#include "ccm/ui/UiText.hpp"
#include "ccm/ui/YuGiOhBandaiCardEditDialog.hpp"
#include "ccm/ui/YuGiOhBandaiCardListPanel.hpp"
#include "ccm/ui/YuGiOhBandaiSelectedCardPanel.hpp"
#include "ccm/ui/YuGiOhBandaiSetCompletionPanel.hpp"

#include <QDialog>
#include <QSplitter>

namespace ccm::ui {

YuGiOhBandaiGameView::YuGiOhBandaiGameView(ConfigService& config,
                                           CollectionService<YuGiOhBandaiCard>& collection, SetService& sets,
                                           ImageService& images, CardPreviewService& cardPreview,
                                           IGameModule& module, YuGiOhBandaiSetCatalogService& catalogStore)
    : config_(config),
      collection_(collection),
      sets_(sets),
      images_(images),
      cardPreview_(cardPreview),
      module_(module),
      catalogStore_(catalogStore) {}

const std::vector<Set>& YuGiOhBandaiGameView::setsForDialog() {
    if (!attemptedInitialSetLoad_) {
        attemptedInitialSetLoad_ = true;
        if (auto cached = sets_.getSets(Game::YuGiOhBandai); cached && !cached.value().empty()) {
            setsCache_ = std::move(cached).value();
        }
    }
    return setsCache_;
}

QWidget* YuGiOhBandaiGameView::contentPanel(QWidget* parent) {
    if (content_ != nullptr) return content_;
    content_ = new CollectionChrome(QStringLiteral("Set Completion"), parent);
    list_ = new YuGiOhBandaiCardListPanel(content_->cardSplitter());
    selected_ = new YuGiOhBandaiSelectedCardPanel(content_->cardSplitter(), images_, cardPreview_);
    content_->cardSplitter()->addWidget(selected_);
    content_->cardSplitter()->addWidget(list_);
    content_->cardSplitter()->setSizes({360, 800});
    completion_ = new YuGiOhBandaiSetCompletionPanel(content_->secondPage(), catalogStore_);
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

QWidget* YuGiOhBandaiGameView::listPanel(QWidget* parent) {
    if (list_ == nullptr) list_ = new YuGiOhBandaiCardListPanel(parent);
    return list_;
}
QWidget* YuGiOhBandaiGameView::selectedPanel(QWidget* parent) {
    if (selected_ == nullptr) {
        selected_ = new YuGiOhBandaiSelectedCardPanel(parent, images_, cardPreview_);
    }
    return selected_;
}
CardListHost* YuGiOhBandaiGameView::listHost() const noexcept { return list_; }
SelectedCardHost* YuGiOhBandaiGameView::selectedHost() const noexcept { return selected_; }

void YuGiOhBandaiGameView::refreshCollection(std::optional<std::uint32_t> selectId) {
    if (content_ == nullptr && list_ == nullptr) return;
    auto loaded = collection_.list(Game::YuGiOhBandai);
    if (!loaded) {
        showMessage(content_, "Failed to load Yu-Gi-Oh! (Bandai) collection: " + loaded.error(),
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

void YuGiOhBandaiGameView::onAddCard(QWidget* parentWindow) {
    if (cardEditModalIsActive()) {
        showMessage(parentWindow, qUtf8(kCardEditModalBlockedUtf8), QStringLiteral("Add card"));
        return;
    }
    YuGiOhBandaiCard fresh;
    fresh.amount = 1;
    fresh.language = Language::Japanese;
    fresh.condition = Condition::NearMint;
    YuGiOhBandaiCardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Create, fresh,
                                      &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    auto added = collection_.add(Game::YuGiOhBandai, dialog.card());
    if (!added) {
        showMessage(parentWindow, "Failed to add card: " + added.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    refreshCollection(added.value());
}

void YuGiOhBandaiGameView::onEditCard(QWidget* parentWindow) {
    if (list_ == nullptr || list_->selectedCount() != 1 || !list_->selected() || cardEditModalIsActive()) {
        showMessage(parentWindow, QStringLiteral("Select a single card to edit."), QStringLiteral("Edit"));
        return;
    }
    YuGiOhBandaiCardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Edit,
                                      *list_->selected(), &setsForDialog());
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    if (auto updated = collection_.update(Game::YuGiOhBandai, dialog.card()); !updated) {
        showMessage(parentWindow, "Failed to update card: " + updated.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    refreshCollection();
}

void YuGiOhBandaiGameView::onDeleteCard(QWidget* parentWindow) {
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
        if (auto removed = collection_.remove(Game::YuGiOhBandai, card.id); !removed) {
            showMessage(parentWindow, "Failed to delete card: " + removed.error(), QStringLiteral("Error"),
                        QMessageBox::Critical);
            break;
        }
    }
    refreshCollection();
}

std::string YuGiOhBandaiGameView::onUpdateSets(QWidget* parentWindow) {
    auto* source = dynamic_cast<YuGiOhBandaiSetSource*>(&module_.setSource());
    if (source == nullptr) {
        showMessage(parentWindow, QStringLiteral("Yu-Gi-Oh! (Bandai) set source unavailable."),
                    QStringLiteral("Error"), QMessageBox::Critical);
        return "Update failed";
    }
    auto both = source->fetchAllWithCatalog();
    if (!both) {
        showMessage(parentWindow, "Failed to update sets: " + both.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return "Update failed";
    }
    if (auto saved = sets_.saveSets(Game::YuGiOhBandai, both.value().sets); !saved) {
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
        if (auto loaded = collection_.list(Game::YuGiOhBandai)) {
            completion_->setCollection(std::move(loaded).value());
        }
    }
    showMessage(parentWindow,
                "Updated " + std::to_string(both.value().sets.size()) + " Yu-Gi-Oh! (Bandai) sets and " +
                    std::to_string(both.value().catalog.packs.size()) + " set checklists.",
                QStringLiteral("Sets updated"));
    return "Yu-Gi-Oh! (Bandai) sets updated.";
}

void YuGiOhBandaiGameView::setFilter(std::string_view filter) {
    if (content_) content_->setFilterText(qUtf8(filter));
    if (list_) list_->setFilter(filter);
}
void YuGiOhBandaiGameView::nudgeSelection(int delta) {
    if (list_) list_->nudgeSelection(delta);
}
void YuGiOhBandaiGameView::applyTheme() {
    if (content_) content_->refreshToolbarIcons();
    if (list_) list_->refreshIconColors();
    if (selected_) selected_->refreshIconColors();
}

}  // namespace ccm::ui
