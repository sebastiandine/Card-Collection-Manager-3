#include "ccm/ui/YuGiOhBandaiCardListPanel.hpp"

#include "ccm/services/CardFilter.hpp"
#include "ccm/ui/SvgIcons.hpp"

namespace ccm::ui {

YuGiOhBandaiCardListPanel::YuGiOhBandaiCardListPanel(QWidget* parent)
    : BaseCardListPanel<YuGiOhBandaiCard, YuGiOhBandaiSortColumn>(parent) {
    buildLayout();
}

std::vector<YuGiOhBandaiCardListPanel::TextColumnSpec>
YuGiOhBandaiCardListPanel::declareTextColumns() const {
    return {{"Name", 200, ColumnAlign::Left, YuGiOhBandaiSortColumn::Name},
            {"Set", 150, ColumnAlign::Left, YuGiOhBandaiSortColumn::SetReleaseDate},
            {"No.", 70, ColumnAlign::Left, YuGiOhBandaiSortColumn::SetNo},
            {"Rarity", 100, ColumnAlign::Left, YuGiOhBandaiSortColumn::Rarity},
            {"Amount", 70, ColumnAlign::Right, YuGiOhBandaiSortColumn::Amount},
            {"Condition", 100, ColumnAlign::Left, YuGiOhBandaiSortColumn::Condition},
            {"Language", 100, ColumnAlign::Left, YuGiOhBandaiSortColumn::Language},
            {"Note", 180, ColumnAlign::Left, YuGiOhBandaiSortColumn::Note}};
}

std::vector<YuGiOhBandaiCardListPanel::IconColumnSpec>
YuGiOhBandaiCardListPanel::declareIconColumns() const {
    constexpr int width = 36;
    return {{kSvgHolo, width, YuGiOhBandaiSortColumn::Holo},
            {kSvgSigned, width, YuGiOhBandaiSortColumn::Signed},
            {kSvgAltered, width, YuGiOhBandaiSortColumn::Altered}};
}

std::string YuGiOhBandaiCardListPanel::renderTextCell(const YuGiOhBandaiCard& card,
                                                      std::size_t idx) const {
    switch (idx) {
        case 0: return card.name;
        case 1: return card.set.name;
        case 2: return card.setNo;
        case 3: return card.rarity;
        case 4: return std::to_string(card.amount);
        case 5: return std::string(to_string(card.condition));
        case 6: return std::string(to_string(card.language));
        case 7: return card.note;
    }
    return {};
}

bool YuGiOhBandaiCardListPanel::isIconColumnSet(const YuGiOhBandaiCard& card, std::size_t idx) const {
    switch (idx) {
        case 0: return card.holo;
        case 1: return card.signed_;
        case 2: return card.altered;
    }
    return false;
}

void YuGiOhBandaiCardListPanel::sortBy(YuGiOhBandaiSortColumn column, bool ascending) {
    sortYuGiOhBandaiCards(mutableCards(), column, ascending);
}

bool YuGiOhBandaiCardListPanel::matchesFilter(const YuGiOhBandaiCard& card,
                                              std::string_view filter) const {
    return matchesYuGiOhBandaiFilter(card, filter);
}

}  // namespace ccm::ui
