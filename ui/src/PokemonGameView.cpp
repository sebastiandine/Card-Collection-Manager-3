#include "ccm/ui/PokemonGameView.hpp"

#include "ccm/games/pokemon/PokemonCollectionSetSync.hpp"
#include "ccm/games/pokemon/PokemonSetSource.hpp"
#include "ccm/games/pokemonjp/JapanesePokemonSetSource.hpp"
#include "ccm/ui/CardEditModalGuard.hpp"
#include "ccm/ui/CardListHost.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/PokemonCardEditDialog.hpp"
#include "ccm/ui/PokemonCardListPanel.hpp"
#include "ccm/ui/PokemonSelectedCardPanel.hpp"
#include "ccm/ui/PokemonSetCompletionPanel.hpp"
#include "ccm/ui/SelectedCardHost.hpp"
#include "ccm/ui/UiText.hpp"

#include <QDialog>
#include <QSplitter>

namespace ccm::ui {

PokemonGameView::PokemonGameView(ConfigService& config, CollectionService<PokemonCard>& collection,
                                 SetService& sets, ImageService& images, CardPreviewService& cardPreview,
                                 IGameModule& westModule, IGameModule& asiaModule,
                                 PokemonSetCatalogService& catalogStore)
    : config_(config),
      collection_(collection),
      sets_(sets),
      images_(images),
      cardPreview_(cardPreview),
      westModule_(westModule),
      asiaModule_(asiaModule),
      catalogStore_(catalogStore) {}

void PokemonGameView::ensureSetsLoaded() {
    if (attemptedInitialSetLoad_) return;
    attemptedInitialSetLoad_ = true;
    auto loadOrRefresh = [this](Game game, std::vector<Set>& cache) {
        auto cached = sets_.getSets(game);
        if (cached && !cached.value().empty()) {
            cache = std::move(cached).value();
            return;
        }
        if (auto refreshed = sets_.updateSets(game)) cache = std::move(refreshed).value();
    };
    loadOrRefresh(Game::Pokemon, setsCacheWest_);
    loadOrRefresh(Game::JapanesePokemon, setsCacheAsia_);
}

const std::vector<Set>& PokemonGameView::setsForDialog(PokemonRegion region) {
    ensureSetsLoaded();
    auto& cache = region == PokemonRegion::Asia ? setsCacheAsia_ : setsCacheWest_;
    if (cache.empty()) {
        const Game game = region == PokemonRegion::Asia ? Game::JapanesePokemon : Game::Pokemon;
        if (auto loaded = sets_.getSets(game)) cache = std::move(loaded).value();
    }
    return cache;
}

QWidget* PokemonGameView::contentPanel(QWidget* parent) {
    if (content_ != nullptr) return content_;
    content_ = new CollectionChrome(QStringLiteral("Set Completion"), parent);
    list_ = new PokemonCardListPanel(content_->cardSplitter());
    selected_ = new PokemonSelectedCardPanel(content_->cardSplitter(), images_, cardPreview_);
    content_->cardSplitter()->addWidget(selected_);
    content_->cardSplitter()->addWidget(list_);
    content_->cardSplitter()->setSizes({360, 800});
    completion_ = new PokemonSetCompletionPanel(content_->secondPage(), catalogStore_);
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

QWidget* PokemonGameView::listPanel(QWidget* parent) {
    if (list_ == nullptr) list_ = new PokemonCardListPanel(parent);
    return list_;
}
QWidget* PokemonGameView::selectedPanel(QWidget* parent) {
    if (selected_ == nullptr) selected_ = new PokemonSelectedCardPanel(parent, images_, cardPreview_);
    return selected_;
}
CardListHost* PokemonGameView::listHost() const noexcept { return list_; }
SelectedCardHost* PokemonGameView::selectedHost() const noexcept { return selected_; }

void PokemonGameView::refreshCollection(std::optional<std::uint32_t> selectId) {
    if (content_ == nullptr && list_ == nullptr) return;
    auto loaded = collection_.list(Game::Pokemon);
    if (!loaded) {
        showMessage(content_, "Failed to load Pokemon collection: " + loaded.error(),
                    QStringLiteral("Error"), QMessageBox::Critical);
        return;
    }
    auto cards = std::move(loaded).value();
    if (completion_) completion_->setCollection(cards);
    if (list_) {
        list_->setCards(cards, selectId);
        list_->activateSelection();
        if (selected_) selected_->setCard(list_->selected());
    }
}

void PokemonGameView::onAddCard(QWidget* parentWindow) {
    if (cardEditModalIsActive()) {
        showMessage(parentWindow, qUtf8(kCardEditModalBlockedUtf8), QStringLiteral("Add card"));
        return;
    }
    PokemonCard fresh;
    fresh.amount = 1;
    fresh.region = PokemonRegion::West;
    fresh.language = Language::English;
    fresh.condition = Condition::NearMint;
    PokemonCardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Create, fresh,
                                 &setsForDialog(PokemonRegion::West), &setsForDialog(PokemonRegion::Asia));
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    auto added = collection_.add(Game::Pokemon, dialog.card());
    if (!added) {
        showMessage(parentWindow, "Failed to add card: " + added.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    PokemonCard persisted = dialog.card();
    persisted.id = added.value();
    if (auto normalized = images_.normalizeNamesForPersistedCard(
            Game::Pokemon, persisted.id, persisted.set.name, persisted.name, persisted.images)) {
        if (normalized.value() != persisted.images) {
            persisted.images = std::move(normalized).value();
            collection_.update(Game::Pokemon, persisted);
        }
    }
    refreshCollection(added.value());
}

void PokemonGameView::onEditCard(QWidget* parentWindow) {
    if (list_ == nullptr || list_->selectedCount() != 1 || !list_->selected() || cardEditModalIsActive()) {
        showMessage(parentWindow, QStringLiteral("Select a single card to edit."), QStringLiteral("Edit"));
        return;
    }
    PokemonCardEditDialog dialog(parentWindow, images_, sets_, cardPreview_, EditMode::Edit, *list_->selected(),
                                 &setsForDialog(PokemonRegion::West), &setsForDialog(PokemonRegion::Asia));
    CardEditModalGuard guard;
    if (dialog.exec() != QDialog::Accepted) return;
    if (auto updated = collection_.update(Game::Pokemon, dialog.card()); !updated) {
        showMessage(parentWindow, "Failed to update card: " + updated.error(), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return;
    }
    refreshCollection();
}

void PokemonGameView::onDeleteCard(QWidget* parentWindow) {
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
        if (auto removed = collection_.remove(Game::Pokemon, card.id); !removed) {
            showMessage(parentWindow, "Failed to delete card: " + removed.error(), QStringLiteral("Error"),
                        QMessageBox::Critical);
            break;
        }
    }
    refreshCollection();
}

std::string PokemonGameView::onUpdateSets(QWidget* parentWindow) {
    auto* west = dynamic_cast<PokemonSetSource*>(&westModule_.setSource());
    auto* asia = dynamic_cast<JapanesePokemonSetSource*>(&asiaModule_.setSource());
    if (west == nullptr || asia == nullptr) {
        showMessage(parentWindow, QStringLiteral("Pokemon set source unavailable."), QStringLiteral("Error"),
                    QMessageBox::Critical);
        return "Update failed";
    }
    auto westBoth = west->fetchAllWithCatalog();
    auto asiaBoth = asia->fetchAllWithCatalog();
    std::string westErr;
    std::string asiaErr;
    std::size_t westSets = 0;
    std::size_t asiaSets = 0;
    std::size_t westPacks = 0;
    std::size_t asiaPacks = 0;
    if (westBoth) {
        if (auto saved = sets_.saveSets(Game::Pokemon, westBoth.value().sets); !saved) westErr = saved.error();
        else if (auto catalog = catalogStore_.save(PokemonRegion::West, westBoth.value().catalog); !catalog) {
            westErr = "sets saved, but catalog failed: " + catalog.error();
        } else {
            setsCacheWest_ = westBoth.value().sets;
            westSets = setsCacheWest_.size();
            westPacks = westBoth.value().catalog.packs.size();
        }
    } else {
        westErr = westBoth.error();
    }
    if (asiaBoth) {
        if (auto saved = sets_.saveSets(Game::JapanesePokemon, asiaBoth.value().sets); !saved) {
            asiaErr = saved.error();
        } else if (auto catalog = catalogStore_.save(PokemonRegion::Asia, asiaBoth.value().catalog); !catalog) {
            asiaErr = "sets saved, but catalog failed: " + catalog.error();
        } else {
            setsCacheAsia_ = asiaBoth.value().sets;
            asiaSets = setsCacheAsia_.size();
            asiaPacks = asiaBoth.value().catalog.packs.size();
        }
    } else {
        asiaErr = asiaBoth.error();
    }
    std::size_t synced = 0;
    std::string collectionErr;
    if (auto loaded = collection_.list(Game::Pokemon)) {
        auto cards = std::move(loaded).value();
        synced = syncPokemonCollectionSets(cards, setsCacheWest_, setsCacheAsia_);
        if (synced > 0) {
            if (auto saved = collection_.saveAll(Game::Pokemon, std::move(cards)); !saved) {
                collectionErr = saved.error();
                synced = 0;
            } else {
                refreshCollection();
            }
        }
    } else {
        collectionErr = loaded.error();
    }
    if (completion_) {
        completion_->reloadFromStore();
        if (auto loaded = collection_.list(Game::Pokemon)) completion_->setCollection(std::move(loaded).value());
    }
    if (!westErr.empty() && !asiaErr.empty()) {
        showMessage(parentWindow, "Failed to update West: " + westErr + "\nFailed to update Asia: " + asiaErr,
                    QStringLiteral("Error"), QMessageBox::Critical);
        return "Update failed";
    }
    if (!westErr.empty() || !asiaErr.empty()) {
        showMessage(parentWindow,
                    "Updated " + std::to_string(westSets) + " West / " + std::to_string(asiaSets) +
                        " Asia sets, with an error: " + (westErr.empty() ? asiaErr : westErr),
                    QStringLiteral("Sets partially updated"), QMessageBox::Warning);
        return "Pokemon sets partially updated.";
    }
    std::string body = "Updated " + std::to_string(westSets) + " West sets (" + std::to_string(westPacks) +
                       " checklists) and " + std::to_string(asiaSets) + " Asia sets (" +
                       std::to_string(asiaPacks) + " checklists).";
    if (synced > 0) body += "\nSynced set metadata on " + std::to_string(synced) + " collection card(s).";
    if (!collectionErr.empty()) body += "\nCollection sync failed: " + collectionErr;
    showMessage(parentWindow, body, QStringLiteral("Sets updated"),
                collectionErr.empty() ? QMessageBox::Information : QMessageBox::Warning);
    return "Pokemon sets updated.";
}

void PokemonGameView::setFilter(std::string_view filter) {
    if (content_) content_->setFilterText(qUtf8(filter));
    if (list_) list_->setFilter(filter);
}
void PokemonGameView::nudgeSelection(int delta) {
    if (list_) list_->nudgeSelection(delta);
}
void PokemonGameView::applyTheme() {
    if (content_) content_->refreshToolbarIcons();
    if (list_) list_->refreshIconColors();
    if (selected_) selected_->refreshIconColors();
}

}  // namespace ccm::ui
