#pragma once

#include "ccm/domain/Enums.hpp"
#include "ccm/domain/Set.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

class QWidget;

namespace ccm::ui {

class CardListHost;
class SelectedCardHost;

class IGameView {
public:
    virtual ~IGameView() = default;

    [[nodiscard]] virtual Game gameId() const noexcept = 0;
    [[nodiscard]] virtual std::string displayName() const = 0;

    virtual QWidget* listPanel(QWidget* parent) = 0;
    virtual QWidget* selectedPanel(QWidget* parent) = 0;
    virtual QWidget* contentPanel(QWidget* parent) = 0;

    [[nodiscard]] virtual QWidget* contentPanelIfCreated() const noexcept = 0;
    [[nodiscard]] virtual bool hostsOwnLayout() const noexcept { return true; }

    [[nodiscard]] virtual CardListHost* listHost() const noexcept = 0;
    [[nodiscard]] virtual SelectedCardHost* selectedHost() const noexcept = 0;

    virtual void refreshCollection(std::optional<std::uint32_t> selectId = std::nullopt) = 0;
    virtual void onAddCard(QWidget* parentWindow) = 0;
    virtual void onEditCard(QWidget* parentWindow) = 0;
    virtual void onDeleteCard(QWidget* parentWindow) = 0;
    virtual std::string onUpdateSets(QWidget* parentWindow) = 0;
    virtual void setFilter(std::string_view filter) = 0;
    virtual void nudgeSelection(int delta) = 0;
    virtual void applyTheme() = 0;

    [[nodiscard]] virtual std::string updateSetsMenuLabel() const = 0;
};

}  // namespace ccm::ui
