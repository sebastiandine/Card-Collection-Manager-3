#pragma once

#include "ccm/domain/YuGiOhBandaiCard.hpp"
#include "ccm/ports/ICardPreviewSource.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/ui/BaseCardEditDialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>

#include <atomic>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ccm::ui {

class YuGiOhBandaiCardEditDialog final : public BaseCardEditDialog<YuGiOhBandaiCard> {
public:
    YuGiOhBandaiCardEditDialog(QWidget* parent, ImageService& imageService, SetService& setService,
                               CardPreviewService& cardPreview, EditMode mode,
                               YuGiOhBandaiCard initial,
                               const std::vector<Set>* preloadedSets = nullptr);
    ~YuGiOhBandaiCardEditDialog() override;

protected:
    void buildFlagsRow(QHBoxLayout* flagsBox) override;
    void appendExtraRows(QGridLayout* grid) override;
    void readExtraFromCard() override;
    void writeExtraToCard() override;
    [[nodiscard]] std::span<const Language> languagesForChoice() const override;
    [[nodiscard]] std::string updateMenuName() const override { return "Update Yu-Gi-Oh! (Bandai)"; }
    void onCardLookupContextChanged() override;
    [[nodiscard]] bool validateExtraFields() override;

private:
    struct State {
        std::atomic<bool> alive{true};
    };

    void detect(bool byNumber);
    void applyPrints(Result<std::vector<AutoDetectedPrint>> detected, bool showFailure);

    CardPreviewService& cardPreview_;
    std::shared_ptr<State> state_;
    QLineEdit* setNo_{nullptr};
    QPushButton* next_{nullptr};
    QComboBox* rarity_{nullptr};
    QCheckBox* holo_{nullptr};
    QCheckBox* signed_{nullptr};
    QCheckBox* altered_{nullptr};
    std::vector<AutoDetectedPrint> cached_;
    std::size_t ring_{0};
};

}  // namespace ccm::ui
