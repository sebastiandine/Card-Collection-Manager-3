#include "ccm/ui/MagicCardListPanel.hpp"

#include "ccm/services/CardFilter.hpp"
#include "ccm/ui/SvgIcons.hpp"

namespace ccm::ui {

MagicCardListPanel::MagicCardListPanel(QWidget* parent)
    : BaseCardListPanel<MagicCard, MagicSortColumn>(parent) {
    buildLayout();
}

std::vector<MagicCardListPanel::TextColumnSpec> MagicCardListPanel::declareTextColumns() const {
    return {
        {"Name", 220, ColumnAlign::Left, MagicSortColumn::Name},
        {"Set", 180, ColumnAlign::Left, MagicSortColumn::SetReleaseDate},
        {"Amount", 70, ColumnAlign::Right, MagicSortColumn::Amount},
        {"Condition", 100, ColumnAlign::Left, MagicSortColumn::Condition},
        {"Language", 100, ColumnAlign::Left, MagicSortColumn::Language},
        {"Note", 220, ColumnAlign::Left, MagicSortColumn::Note},
    };
}

std::vector<MagicCardListPanel::IconColumnSpec> MagicCardListPanel::declareIconColumns() const {
    constexpr int kFlagColWidth = 36;
    return {
        {kSvgFoil, kFlagColWidth, MagicSortColumn::Foil},
        {kSvgSigned, kFlagColWidth, MagicSortColumn::Signed},
        {kSvgAltered, kFlagColWidth, MagicSortColumn::Altered},
    };
}

std::string MagicCardListPanel::renderTextCell(const MagicCard& card, std::size_t idx) const {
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

bool MagicCardListPanel::isIconColumnSet(const MagicCard& card, std::size_t idx) const {
    switch (idx) {
        case 0: return card.foil;
        case 1: return card.signed_;
        case 2: return card.altered;
    }
    return false;
}

void MagicCardListPanel::sortBy(MagicSortColumn column, bool ascending) {
    sortMagicCards(mutableCards(), column, ascending);
}

bool MagicCardListPanel::matchesFilter(const MagicCard& card, std::string_view filter) const {
    return matchesMagicFilter(card, filter);
}

}  // namespace ccm::ui
