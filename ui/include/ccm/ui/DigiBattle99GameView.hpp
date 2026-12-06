#pragma once

#include "ccm/domain/DigiBattle99Card.hpp"
#include "ccm/games/IGameModule.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/services/CollectionService.hpp"
#include "ccm/services/ConfigService.hpp"
#include "ccm/services/DigiBattle99SetCatalogService.hpp"
#include "ccm/services/ImageService.hpp"
#include "ccm/services/SetService.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/IGameView.hpp"

#include <string>
#include <vector>

namespace ccm::ui {

class DigiBattle99CardListPanel;
class DigiBattle99SelectedCardPanel;
class DigiBattle99SetCompletionPanel;

class DigiBattle99GameView final : public IGameView {
public:
    DigiBattle99GameView(ConfigService& config, CollectionService<DigiBattle99Card>& collection,
                         SetService& sets, ImageService& images, CardPreviewService& cardPreview,
                         IGameModule& module, DigiBattle99SetCatalogService& catalogStore);

    [[nodiscard]] Game gameId() const noexcept override { return Game::DigiBattle99; }
    [[nodiscard]] std::string displayName() const override { return "Digimon (Digi-Battle)"; }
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
        return "Update Digimon (Digi-Battle)";
    }

private:
    const std::vector<Set>& setsForDialog();

    ConfigService& config_;
    CollectionService<DigiBattle99Card>& collection_;
    SetService& sets_;
    ImageService& images_;
    CardPreviewService& cardPreview_;
    IGameModule& module_;
    DigiBattle99SetCatalogService& catalogStore_;
    CollectionChrome* content_{nullptr};
    DigiBattle99CardListPanel* list_{nullptr};
    DigiBattle99SelectedCardPanel* selected_{nullptr};
    DigiBattle99SetCompletionPanel* completion_{nullptr};
    std::vector<Set> setsCache_;
    bool attemptedInitialSetLoad_{false};
};

}  // namespace ccm::ui
