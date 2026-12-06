#include "ccm/ui/PokemonCardListPanel.hpp"

#include "ccm/services/CardFilter.hpp"
#include "ccm/ui/SvgIcons.hpp"

namespace ccm::ui {

PokemonCardListPanel::PokemonCardListPanel(QWidget* parent)
    : BaseCardListPanel<PokemonCard, PokemonSortColumn>(parent) {
    buildLayout();
}

std::vector<PokemonCardListPanel::TextColumnSpec> PokemonCardListPanel::declareTextColumns() const {
    return {
        {"Name", 220, ColumnAlign::Left, PokemonSortColumn::Name},
        {"Set", 180, ColumnAlign::Left, PokemonSortColumn::SetReleaseDate},
        {"Amount", 70, ColumnAlign::Right, PokemonSortColumn::Amount},
        {"Condition", 100, ColumnAlign::Left, PokemonSortColumn::Condition},
        {"Language", 100, ColumnAlign::Left, PokemonSortColumn::Language},
        {"Note", 220, ColumnAlign::Left, PokemonSortColumn::Note},
    };
}

std::vector<PokemonCardListPanel::IconColumnSpec> PokemonCardListPanel::declareIconColumns() const {
    constexpr int width = 36;
    return {{kSvgHolo, width, PokemonSortColumn::Holo},
            {kSvgFirstEdition, width, PokemonSortColumn::FirstEdition},
            {kSvgSigned, width, PokemonSortColumn::Signed},
            {kSvgAltered, width, PokemonSortColumn::Altered}};
}

std::string PokemonCardListPanel::renderTextCell(const PokemonCard& card, std::size_t idx) const {
    switch (idx) {
        case 0: return card.name;
        case 1: return card.set.name;
        case 2: return std::to_string(card.amount);
        case 3: return std::string(to_string(card.condition));
        case 4: return std::string(to_string(card.language));
        case 5: return card.note;
    }
    return {};
}

bool PokemonCardListPanel::isIconColumnSet(const PokemonCard& card, std::size_t idx) const {
    switch (idx) {
        case 0: return card.holo;
        case 1: return card.firstEdition;
        case 2: return card.signed_;
        case 3: return card.altered;
    }
    return false;
}

void PokemonCardListPanel::sortBy(PokemonSortColumn column, bool ascending) {
    sortPokemonCards(mutableCards(), column, ascending);
}

bool PokemonCardListPanel::matchesFilter(const PokemonCard& card, std::string_view filter) const {
    return matchesPokemonFilter(card, filter);
}

}  // namespace ccm::ui
