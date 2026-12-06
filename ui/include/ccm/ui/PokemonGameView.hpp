#pragma once

#include "ccm/domain/PokemonCard.hpp"
#include "ccm/games/IGameModule.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/services/CollectionService.hpp"
#include "ccm/services/ConfigService.hpp"
#include "ccm/services/ImageService.hpp"
#include "ccm/services/PokemonSetCatalogService.hpp"
#include "ccm/services/SetService.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/IGameView.hpp"

#include <string>
#include <vector>

namespace ccm::ui {

class PokemonCardListPanel;
class PokemonSelectedCardPanel;
class PokemonSetCompletionPanel;

class PokemonGameView final : public IGameView {
public:
    PokemonGameView(ConfigService& config, CollectionService<PokemonCard>& collection, SetService& sets,
                    ImageService& images, CardPreviewService& cardPreview, IGameModule& westModule,
                    IGameModule& asiaModule, PokemonSetCatalogService& catalogStore);

    [[nodiscard]] Game gameId() const noexcept override { return Game::Pokemon; }
    [[nodiscard]] std::string displayName() const override { return "Pokemon"; }
    QWidget* listPanel(QWidget* parent) override;
    QWidget* selectedPanel(QWidget* parent) override;
    QWidget* contentPanel(QWidget* parent) override;
    [[nodiscard]] QWidget* contentPanelIfCreated() const noexcept override { return content_; }
    [[nodiscard]] CardListHost* listHost() const noexcept override;
    [[nodiscard]] SelectedCardHost* selectedHost() const noexcept override;
    void refreshCollection(std::optional<std::uint32_t> selectId = std::nullopt) override;
    void onAddCard(QWidget* parentWindow) override;
    void onEditCard(QWidget* parentWindow) override;
    void onDeleteCard(QWidget* parentWindow) override;
    std::string onUpdateSets(QWidget* parentWindow) override;
    void setFilter(std::string_view filter) override;
    void nudgeSelection(int delta) override;
    void applyTheme() override;
    [[nodiscard]] std::string updateSetsMenuLabel() const override { return "Update Pokemon"; }

private:
    void ensureSetsLoaded();
    const std::vector<Set>& setsForDialog(PokemonRegion region);

    ConfigService& config_;
    CollectionService<PokemonCard>& collection_;
    SetService& sets_;
    ImageService& images_;
    CardPreviewService& cardPreview_;
    IGameModule& westModule_;
    IGameModule& asiaModule_;
    PokemonSetCatalogService& catalogStore_;
    CollectionChrome* content_{nullptr};
    PokemonCardListPanel* list_{nullptr};
    PokemonSelectedCardPanel* selected_{nullptr};
    PokemonSetCompletionPanel* completion_{nullptr};
    std::vector<Set> setsCacheWest_;
    std::vector<Set> setsCacheAsia_;
    bool attemptedInitialSetLoad_{false};
};

}  // namespace ccm::ui
