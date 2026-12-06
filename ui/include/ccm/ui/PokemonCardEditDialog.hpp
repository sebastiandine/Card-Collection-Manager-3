#pragma once

#include "ccm/domain/PokemonCard.hpp"
#include "ccm/ports/ICardPreviewSource.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/ui/BaseCardEditDialog.hpp"

#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include <atomic>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ccm::ui {

class SwitchCtrl;
class VariantImagePreviewDialog;

class PokemonCardEditDialog final : public BaseCardEditDialog<PokemonCard> {
public:
    PokemonCardEditDialog(QWidget* parent, ImageService& imageService, SetService& setService,
                          CardPreviewService& cardPreview, EditMode mode, PokemonCard initial,
                          const std::vector<Set>* westSets = nullptr,
                          const std::vector<Set>* asiaSets = nullptr);
    ~PokemonCardEditDialog() override;

protected:
    void appendPreSetRows(QGridLayout* grid) override;
    void buildFlagsRow(QHBoxLayout* flagsBox) override;
    void appendExtraRows(QGridLayout* grid) override;
    void readExtraFromCard() override;
    void writeExtraToCard() override;
    [[nodiscard]] std::string updateMenuName() const override { return "Update Pokemon"; }
    void onCardLookupContextChanged() override;
    [[nodiscard]] std::span<const Language> languagesForChoice() const override;

private:
    struct VariantFetchState {
        std::atomic<bool> alive{true};
    };

    void applyRegion(PokemonRegion region, bool clearSetIfMissing);
    void autoDetectFromApi();
    void clearCachedPrintVariants();
    void requestVariantsAsync(unsigned epoch, std::string name, std::string setId, bool fillSetNo,
                              bool showFailure);
    void requestBySetNoAsync(unsigned epoch, std::string setId, std::string setNo, bool showFailure);
    void applyDetectedVariants(unsigned epoch, Result<std::vector<AutoDetectedPrint>> detected,
                               bool fillSetNo, bool fillName, bool showFailure);
    void rebuildVariantRingFromCache();
    void refreshVariantNextControls();
    void refreshSetNoRowMode();
    void stepVariantRing(int delta);
    void scheduleDeferredVariantPrefetch();
    void ensureUnnumberedPreviewOpen();
    void refreshUnnumberedPreview();
    [[nodiscard]] bool isUnnumberedPromoSelected() const;
    [[nodiscard]] std::string currentRingSetNo() const;
    [[nodiscard]] Game backendGame() const noexcept;
    [[nodiscard]] PokemonRegion currentRegion() const noexcept;
    [[nodiscard]] static std::string normalizedStoredSetNo(std::string_view setNo);

    EditMode dialogMode_;
    unsigned variantFetchEpoch_{0};
    unsigned previewFetchEpoch_{0};
    CardPreviewService& cardPreview_;
    const std::vector<Set>* westSets_{nullptr};
    const std::vector<Set>* asiaSets_{nullptr};
    std::shared_ptr<VariantFetchState> variantFetchState_;
    SwitchCtrl* regionSwitch_{nullptr};
    QLabel* setNoLabel_{nullptr};
    QLineEdit* setNo_{nullptr};
    QPushButton* autoSetNo_{nullptr};
    QPushButton* nextSetNo_{nullptr};
    QCheckBox* holo_{nullptr};
    QCheckBox* firstEdition_{nullptr};
    QCheckBox* signed_{nullptr};
    QCheckBox* altered_{nullptr};
    VariantImagePreviewDialog* unnumberedPreview_{nullptr};
    std::string selectedSetNo_;
    std::vector<AutoDetectedPrint> cachedVariants_;
    std::vector<std::string> uniqueSetNos_;
    std::size_t setNoRingPos_{0};
};

}  // namespace ccm::ui
