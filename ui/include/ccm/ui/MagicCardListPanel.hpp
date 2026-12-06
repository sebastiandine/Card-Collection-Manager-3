#pragma once

#include "ccm/domain/MagicCard.hpp"
#include "ccm/services/CardSorter.hpp"
#include "ccm/ui/BaseCardListPanel.hpp"

namespace ccm::ui {

class MagicCardListPanel final : public BaseCardListPanel<MagicCard, MagicSortColumn> {
public:
    explicit MagicCardListPanel(QWidget* parent);

protected:
    [[nodiscard]] std::vector<TextColumnSpec> declareTextColumns() const override;
    [[nodiscard]] std::vector<IconColumnSpec> declareIconColumns() const override;
    [[nodiscard]] std::string renderTextCell(const MagicCard& card, std::size_t idx) const override;
    [[nodiscard]] bool isIconColumnSet(const MagicCard& card, std::size_t idx) const override;
    void sortBy(MagicSortColumn column, bool ascending) override;
    [[nodiscard]] bool matchesFilter(const MagicCard& card, std::string_view filter) const override;
};

}  // namespace ccm::ui
