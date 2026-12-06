#pragma once

#include "ccm/domain/DigiBattle99Card.hpp"
#include "ccm/ports/ICardPreviewSource.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/ui/BaseCardEditDialog.hpp"

#include <QCheckBox>
#include <QLineEdit>
#include <QPushButton>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace ccm::ui {

class DigiBattle99CardEditDialog final : public BaseCardEditDialog<DigiBattle99Card> {
public:
    DigiBattle99CardEditDialog(QWidget* parent, ImageService& imageService, SetService& setService,
                               CardPreviewService& cardPreview, EditMode mode,
                               DigiBattle99Card initial,
                               const std::vector<Set>* preloadedSets = nullptr);
    ~DigiBattle99CardEditDialog() override;

protected:
    void buildFlagsRow(QHBoxLayout* flagsBox) override;
    void appendExtraRows(QGridLayout* grid) override;
    void readExtraFromCard() override;
    void writeExtraToCard() override;
    [[nodiscard]] std::string updateMenuName() const override {
        return "Update Digimon (Digi-Battle)";
    }
    void onCardLookupContextChanged() override;

private:
    struct State {
        std::atomic<bool> alive{true};
    };

    void detect();
    void applyPrints(Result<std::vector<AutoDetectedPrint>> detected, bool fillName, bool showFailure);
    void clearCache();

    CardPreviewService& cardPreview_;
    std::shared_ptr<State> state_;
    unsigned epoch_{0};
    QLineEdit* setNo_{nullptr};
    QPushButton* next_{nullptr};
    QCheckBox* holo_{nullptr};
    QCheckBox* firstEdition_{nullptr};
    QCheckBox* signed_{nullptr};
    QCheckBox* altered_{nullptr};
    std::vector<AutoDetectedPrint> cached_;
    std::size_t ring_{0};
};

}  // namespace ccm::ui
