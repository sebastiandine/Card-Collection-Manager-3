#pragma once

#include "ccm/domain/MagicCard.hpp"
#include "ccm/ui/BaseCardEditDialog.hpp"

#include <QCheckBox>

namespace ccm::ui {

class MagicCardEditDialog final : public BaseCardEditDialog<MagicCard> {
public:
    MagicCardEditDialog(QWidget* parent, ImageService& imageService, SetService& setService,
                        EditMode mode, MagicCard initial,
                        const std::vector<Set>* preloadedSets = nullptr);

protected:
    void buildFlagsRow(QHBoxLayout* flagsBox) override;
    void readExtraFromCard() override;
    void writeExtraToCard() override;

private:
    QCheckBox* foil_{nullptr};
    QCheckBox* signed_{nullptr};
    QCheckBox* altered_{nullptr};
};

}  // namespace ccm::ui
