#pragma once

#include "ccm/domain/PokemonCard.hpp"
#include "ccm/domain/PokemonSetCatalog.hpp"
#include "ccm/services/PokemonSetCatalogService.hpp"
#include "ccm/services/PokemonSetCompletion.hpp"

#include <QWidget>

#include <optional>
#include <vector>

namespace ccm::ui {

class SetProgressView;

class PokemonSetCompletionPanel : public QWidget {
    Q_OBJECT

public:
    PokemonSetCompletionPanel(QWidget* parent, PokemonSetCatalogService& catalogStore);

    void setCollection(std::vector<PokemonCard> cards);
    void reloadFromStore();

private:
    void rebuild();

    PokemonSetCatalogService& catalogStore_;
    PokemonSetCatalog west_{};
    PokemonSetCatalog asia_{};
    bool westLoaded_{false};
    bool asiaLoaded_{false};
    std::vector<PokemonCard> collection_;
    std::vector<PokemonSetCompletionProgress> rows_;
    std::vector<PokemonRegion> regions_;
    std::vector<Language> languages_;
    SetProgressView* view_{nullptr};
};

}  // namespace ccm::ui
