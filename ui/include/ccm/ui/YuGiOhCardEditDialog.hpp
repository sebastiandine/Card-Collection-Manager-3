#pragma once

#include "ccm/domain/YuGiOhCard.hpp"
#include "ccm/ports/ICardPreviewSource.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/ui/BaseCardEditDialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace ccm::ui {

class SwitchCtrl;

class YuGiOhCardEditDialog final : public BaseCardEditDialog<YuGiOhCard> {
public:
    YuGiOhCardEditDialog(QWidget* parent, ImageService& imageService, SetService& setService,
                         CardPreviewService& cardPreview, EditMode mode, YuGiOhCard initial,
                         const std::vector<Set>* preloadedSets = nullptr);
    ~YuGiOhCardEditDialog() override;

protected:
    void buildFlagsRow(QHBoxLayout* flagsBox) override;
    void customizeSetPickerRow(QHBoxLayout& row, QComboBox* combo) override;
    void appendExtraRows(QGridLayout* grid) override;
    void readExtraFromCard() override;
    void writeExtraToCard() override;
    [[nodiscard]] std::string updateMenuName() const override { return "Update Yu-Gi-Oh!"; }
    void onCardLookupContextChanged() override;
    void onSetSelectionApplied() override;

private:
    struct VariantFetchState {
        std::atomic<bool> alive{true};
    };

    void syncSetModeHint();
    void onSetRowSwitch(bool codeMode);
    void onSetCodeAutoDetect();
    void autoDetectFromApi(bool fillSetNo, bool fillRarity);
    void requestBySetNoAsync(unsigned capturedEpoch, std::string setId, std::string setName,
                             std::string setNo);
    void applyReverseDetectedList(unsigned capturedEpoch,
                                  Result<std::vector<AutoDetectedPrint>> detected);
    void refreshSetNoFullPreview();
    void clearCachedPrintVariants();
    bool fetchAndCachePrintVariants();
    void rebuildVariantRingsFromCache();
    void filterCachedVariantsForCardLanguage();
    void syncRingPositionsToControls();
    void applyRarityStringToChoice(const std::string& rarity);
    [[nodiscard]] std::string currentFullSetNoFromControls() const;
    void refreshVariantNextControls();
    [[nodiscard]] std::string extractSetNoNumeric(std::string_view fullSetNo) const;
    [[nodiscard]] std::string composeFullSetNo(std::string_view numeric) const;
    void scheduleDeferredVariantPrefetch();
    void stepSetNo();
    void stepRarity();

    EditMode dialogMode_;
    unsigned variantFetchEpoch_{0};
    CardPreviewService& cardPreview_;
    std::shared_ptr<VariantFetchState> variantFetchState_;
    QLineEdit* setNo_{nullptr};
    QLabel* setNoPreview_{nullptr};
    QComboBox* rarity_{nullptr};
    QPushButton* autoSetNo_{nullptr};
    QPushButton* nextSetNo_{nullptr};
    QPushButton* autoRarity_{nullptr};
    QPushButton* nextRarity_{nullptr};
    QCheckBox* firstEdition_{nullptr};
    QCheckBox* signed_{nullptr};
    QCheckBox* altered_{nullptr};
    QWidget* setCodeRow_{nullptr};
    QLineEdit* setCode_{nullptr};
    QLabel* setModeHint_{nullptr};
    SwitchCtrl* setSwitch_{nullptr};
    std::vector<AutoDetectedPrint> cachedVariants_;
    std::vector<std::string> uniqueSetCodes_;
    std::vector<std::string> raritiesForCurrentSetCode_;
    std::size_t setCodeRingPos_{0};
    std::size_t rarityRingPos_{0};
};

}  // namespace ccm::ui
