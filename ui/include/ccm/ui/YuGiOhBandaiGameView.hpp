#pragma once

#include "ccm/domain/YuGiOhBandaiCard.hpp"
#include "ccm/games/IGameModule.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/services/CollectionService.hpp"
#include "ccm/services/ConfigService.hpp"
#include "ccm/services/ImageService.hpp"
#include "ccm/services/SetService.hpp"
#include "ccm/services/YuGiOhBandaiSetCatalogService.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/IGameView.hpp"

#include <string>
#include <vector>

namespace ccm::ui {

class YuGiOhBandaiCardListPanel;
class YuGiOhBandaiSelectedCardPanel;
class YuGiOhBandaiSetCompletionPanel;

class YuGiOhBandaiGameView final : public IGameView {
public:
    YuGiOhBandaiGameView(ConfigService& config, CollectionService<YuGiOhBandaiCard>& collection,
                         SetService& sets, ImageService& images, CardPreviewService& cardPreview,
                         IGameModule& module, YuGiOhBandaiSetCatalogService& catalogStore);

    [[nodiscard]] Game gameId() const noexcept override { return Game::YuGiOhBandai; }
    [[nodiscard]] std::string displayName() const override { return "Yu-Gi-Oh! (Bandai)"; }
    QWidget* listPanel(QWidget* parent) override;
    QWidget* selectedPanel(QWidget* parent) override;
    QWidget* contentPanel(QWidget* parent) override;
    [[nodiscard]] QWidget* contentPanelIfCreated() const noexcept override { return content_; }
    [[nodiscard]] CardListHost* listHost() const noexcept override;
    [[nodiscard]] SelectedCardHost* selectedHost() const noexcept override;
    void refreshCollection(std::optional<std::uint32_t> selectId = std::nullopt) override;
    void onAddCard(QWidget* parentWindow) override;
    void onEditCard(QWidget* parentWindow) override;
    void onDeleteCard(QWidget* parentWindow) override;
    std::string onUpdateSets(QWidget* parentWindow) override;
    void setFilter(std::string_view filter) override;
    void nudgeSelection(int delta) override;
    void applyTheme() override;
    [[nodiscard]] std::string updateSetsMenuLabel() const override {
        return "Update Yu-Gi-Oh! (Bandai)";
    }

private:
    const std::vector<Set>& setsForDialog();

    ConfigService& config_;
    CollectionService<YuGiOhBandaiCard>& collection_;
    SetService& sets_;
    ImageService& images_;
    CardPreviewService& cardPreview_;
    IGameModule& module_;
    YuGiOhBandaiSetCatalogService& catalogStore_;
    CollectionChrome* content_{nullptr};
    YuGiOhBandaiCardListPanel* list_{nullptr};
    YuGiOhBandaiSelectedCardPanel* selected_{nullptr};
    YuGiOhBandaiSetCompletionPanel* completion_{nullptr};
    std::vector<Set> setsCache_;
    bool attemptedInitialSetLoad_{false};
};

}  // namespace ccm::ui
