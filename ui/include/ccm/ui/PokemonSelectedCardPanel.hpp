#pragma once

#include "ccm/domain/PokemonCard.hpp"
#include "ccm/ui/BaseSelectedCardPanel.hpp"

namespace ccm::ui {

class PokemonSelectedCardPanel final : public BaseSelectedCardPanel<PokemonCard> {
public:
    PokemonSelectedCardPanel(QWidget* parent, ImageService& imageService,
                             CardPreviewService& cardPreview);

protected:
    [[nodiscard]] std::vector<DetailRowSpec> declareDetailRows() const override;
    [[nodiscard]] std::vector<FlagIconSpec> declareFlagIcons() const override;
    [[nodiscard]] std::string detailValueFor(const PokemonCard& card, DetailKey key) const override;
    [[nodiscard]] bool isFlagSet(const PokemonCard& card, DetailKey key) const override;
    [[nodiscard]] std::tuple<std::string, std::string, std::string>
        previewKey(const PokemonCard& card) const override;
    [[nodiscard]] Game gameId() const noexcept override { return Game::Pokemon; }
    [[nodiscard]] Game previewGameFor(const PokemonCard& card) const noexcept override {
        return pokemonBackendGame(card.region);
    }
};

}  // namespace ccm::ui
