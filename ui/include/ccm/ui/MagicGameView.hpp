#pragma once

#include "ccm/domain/MagicCard.hpp"
#include "ccm/games/IGameModule.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/services/CollectionService.hpp"
#include "ccm/services/ConfigService.hpp"
#include "ccm/services/ImageService.hpp"
#include "ccm/services/SetService.hpp"
#include "ccm/ui/CollectionChrome.hpp"
#include "ccm/ui/IGameView.hpp"

#include <string>
#include <vector>

namespace ccm::ui {

class MagicCardListPanel;
class MagicDeckCheckPanel;
class MagicSelectedCardPanel;

class MagicGameView final : public IGameView {
public:
    MagicGameView(ConfigService& config, CollectionService<MagicCard>& collection, SetService& sets,
                  ImageService& images, CardPreviewService& cardPreview, IGameModule& module);

    [[nodiscard]] Game gameId() const noexcept override { return Game::Magic; }
    [[nodiscard]] std::string displayName() const override { return "Magic"; }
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
    [[nodiscard]] std::string updateSetsMenuLabel() const override { return "Update Magic"; }

private:
    void ensureSetsLoaded();
    const std::vector<Set>& setsForDialog();

    ConfigService& config_;
    CollectionService<MagicCard>& collection_;
    SetService& sets_;
    ImageService& images_;
    CardPreviewService& cardPreview_;
    IGameModule& module_;
    CollectionChrome* content_{nullptr};
    MagicCardListPanel* list_{nullptr};
    MagicSelectedCardPanel* selected_{nullptr};
    MagicDeckCheckPanel* deck_{nullptr};
    std::vector<Set> setsCache_;
    bool attemptedInitialSetLoad_{false};
};

}  // namespace ccm::ui
