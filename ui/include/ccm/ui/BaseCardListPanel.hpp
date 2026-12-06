#pragma once

// Header-only card table. Game subclasses fill the column and sort hooks.
// Flag columns are centered pixmaps; the header is the stock QHeaderView.

#include "ccm/ui/CardListHost.hpp"
#include "ccm/ui/CardTableModel.hpp"
#include "ccm/ui/IconColumnDelegate.hpp"
#include "ccm/ui/SvgIcons.hpp"
#include "ccm/ui/Theme.hpp"
#include "ccm/ui/UiText.hpp"

#include <QClipboard>
#include <QGuiApplication>
#include <QHeaderView>
#include <QItemSelection>
#include <QKeyEvent>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ccm::ui {

enum class ColumnAlign { Left, Right, Center };

template <typename TCard, typename TSortColumn>
class BaseCardListPanel : public CardListHost, private ICardTableSource {
public:
    using card_type = TCard;
    using sort_column_type = TSortColumn;

    void setCards(std::vector<TCard> cards,
                  std::optional<std::uint32_t> preferSelectId = std::nullopt) {
        std::optional<std::vector<std::uint32_t>> keepIds;
        if (preferSelectId) {
            keepIds = std::vector<std::uint32_t>{*preferSelectId};
        } else {
            auto ids = selectedIds();
            if (!ids.empty()) keepIds = keepIdsAfterReload(ids, cards);
        }
        cards_ = std::move(cards);
        if (activeSort_) sortBy(activeSort_->column, activeSort_->ascending);
        rebuildRows(keepIds);
        if (!autoSizedOnce_ && !cards_.empty()) {
            autoSizeAllColumns();
            autoSizedOnce_ = true;
        }
    }

    void setFilter(std::string_view filter) {
        if (filter_ == filter) return;
        filter_.assign(filter);
        auto ids = selectedIds();
        std::optional<std::vector<std::uint32_t>> keepIds;
        if (!ids.empty()) keepIds = std::move(ids);
        rebuildRows(keepIds);
    }

    void refreshIconColors() {
        rebuildIconPixmaps();
        if (view_ != nullptr) view_->viewport()->update();
    }

    [[nodiscard]] const std::vector<TCard>& cards() const noexcept { return cards_; }
    [[nodiscard]] const std::string& filter() const noexcept { return filter_; }

    [[nodiscard]] std::optional<TCard> selected() const {
        const int row = firstSelectedRow();
        if (const TCard* card = cardForRow(row)) return *card;
        return std::nullopt;
    }

    [[nodiscard]] std::size_t selectedCount() const { return selectedRows().size(); }

    [[nodiscard]] std::vector<TCard> selectedCards() const {
        std::vector<TCard> out;
        for (int row : selectedRows()) {
            if (const TCard* card = cardForRow(row)) out.push_back(*card);
        }
        return out;
    }

    [[nodiscard]] std::vector<std::uint32_t> selectedIds() const {
        std::vector<std::uint32_t> out;
        for (int row : selectedRows()) {
            if (const TCard* card = cardForRow(row)) out.push_back(card->id);
        }
        return out;
    }

    void activateSelection() {
        if (view_ == nullptr || model_ == nullptr || model_->rowCount() <= 0) return;
        int row = firstSelectedRow();
        if (row < 0) row = 0;
        selectSingleRow(row, false);
    }

    void nudgeSelection(int delta) {
        if (view_ == nullptr || model_ == nullptr || model_->rowCount() <= 0 || delta == 0) return;
        int row = firstSelectedRow();
        if (row < 0) row = 0;
        int next = row + delta;
        next = std::clamp(next, 0, model_->rowCount() - 1);
        selectSingleRow(next, true);
    }

protected:
    struct TextColumnSpec {
        std::string label;
        int width;
        ColumnAlign align;
        std::optional<TSortColumn> sortColumn;
    };

    struct IconColumnSpec {
        const char* svg;
        int width;
        std::optional<TSortColumn> sortColumn;
    };

    [[nodiscard]] virtual std::vector<TextColumnSpec> declareTextColumns() const = 0;
    [[nodiscard]] virtual std::vector<IconColumnSpec> declareIconColumns() const = 0;
    [[nodiscard]] virtual std::string renderTextCell(const TCard& card, std::size_t idx) const = 0;
    [[nodiscard]] virtual bool isIconColumnSet(const TCard& card, std::size_t idx) const = 0;
    virtual void sortBy(TSortColumn column, bool ascending) = 0;
    [[nodiscard]] virtual bool matchesFilter(const TCard& card, std::string_view filter) const = 0;

    [[nodiscard]] std::vector<TCard>& mutableCards() noexcept { return cards_; }

    explicit BaseCardListPanel(QWidget* parent) : CardListHost(parent) {}

    void buildLayout() {
        textCols_ = declareTextColumns();
        iconCols_ = declareIconColumns();
        if (textCols_.empty()) {
            textCols_.push_back({"Note", 220, ColumnAlign::Left, std::nullopt});
        }
        rebuildIconPixmaps();

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        view_ = new QTableView(this);
        model_ = new CardTableModel(this, view_);
        view_->setModel(model_);
        view_->setSelectionBehavior(QAbstractItemView::SelectRows);
        view_->setSelectionMode(QAbstractItemView::ExtendedSelection);
        view_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view_->setAlternatingRowColors(true);
        view_->setShowGrid(false);
        view_->verticalHeader()->hide();
        view_->horizontalHeader()->setStretchLastSection(true);
        view_->horizontalHeader()->setSectionsClickable(true);
        view_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
        auto* iconDelegate = new IconColumnDelegate(view_);
        for (int column = 0; column < columnCount(); ++column) {
            if (isIconColumn(column)) view_->setItemDelegateForColumn(column, iconDelegate);
        }
        layout->addWidget(view_);

        for (int column = 0; column < columnCount(); ++column) {
            const int width = columnWidth(column);
            if (width > 0) view_->setColumnWidth(column, width);
        }

        connect(view_->horizontalHeader(), &QHeaderView::sectionClicked, this,
                [this](int column) { onHeaderClicked(column); });
        connect(view_->horizontalHeader(), &QHeaderView::sectionHandleDoubleClicked, this,
                [this](int column) { view_->resizeColumnToContents(column); });
        connect(view_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
                [this](const QItemSelection&, const QItemSelection&) {
                    if (inRebuild_) return;
                    emit cardSelectionChanged();
                });
        connect(view_, &QTableView::doubleClicked, this, [this](const QModelIndex&) {
            QTimer::singleShot(0, this, [this]() { emit cardActivated(); });
        });
        view_->installEventFilter(this);
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == view_ && event->type() == QEvent::KeyPress) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (key->matches(QKeySequence::Copy)) {
                copySelectedRowsToClipboard();
                return true;
            }
        }
        return CardListHost::eventFilter(watched, event);
    }

private:
    [[nodiscard]] int leadingTextCount() const {
        return textCols_.empty() ? 0 : static_cast<int>(textCols_.size()) - 1;
    }

    [[nodiscard]] int rowCount() const override {
        return static_cast<int>(filteredIndices_.size());
    }

    [[nodiscard]] int columnCount() const override {
        return leadingTextCount() + static_cast<int>(iconCols_.size()) + 1;
    }

    [[nodiscard]] QString headerText(int column) const override {
        if (isIconColumn(column)) return {};
        const int textIndex = textIndexFor(column);
        if (textIndex < 0 || static_cast<std::size_t>(textIndex) >= textCols_.size()) return {};
        return qUtf8(textCols_[static_cast<std::size_t>(textIndex)].label);
    }

    [[nodiscard]] QString cellText(int row, int column) const override {
        const TCard* card = cardForRow(row);
        if (card == nullptr || isIconColumn(column)) return {};
        const int textIndex = textIndexFor(column);
        if (textIndex < 0) return {};
        return qUtf8(renderTextCell(*card, static_cast<std::size_t>(textIndex)));
    }

    [[nodiscard]] bool isIconColumn(int column) const override {
        const int lead = leadingTextCount();
        return column >= lead && column < lead + static_cast<int>(iconCols_.size());
    }

    [[nodiscard]] bool iconVisible(int row, int column) const override {
        const TCard* card = cardForRow(row);
        if (card == nullptr || !isIconColumn(column)) return false;
        const int iconIndex = column - leadingTextCount();
        return isIconColumnSet(*card, static_cast<std::size_t>(iconIndex));
    }

    [[nodiscard]] QPixmap iconPixmap(int column, bool selected) const override {
        if (!isIconColumn(column)) return {};
        const int iconIndex = column - leadingTextCount();
        const auto& cache = selected ? iconSelected_ : iconNormal_;
        if (iconIndex < 0 || static_cast<std::size_t>(iconIndex) >= cache.size()) return {};
        return cache[static_cast<std::size_t>(iconIndex)];
    }

    [[nodiscard]] Qt::Alignment columnAlignment(int column) const override {
        if (isIconColumn(column)) return Qt::AlignCenter;
        const int textIndex = textIndexFor(column);
        if (textIndex < 0 || static_cast<std::size_t>(textIndex) >= textCols_.size()) {
            return Qt::AlignLeft;
        }
        switch (textCols_[static_cast<std::size_t>(textIndex)].align) {
            case ColumnAlign::Right:  return Qt::AlignRight;
            case ColumnAlign::Center: return Qt::AlignHCenter;
            case ColumnAlign::Left:   return Qt::AlignLeft;
        }
        return Qt::AlignLeft;
    }

    [[nodiscard]] int textIndexFor(int column) const {
        if (column < leadingTextCount()) return column;
        if (isIconColumn(column)) return -1;
        return static_cast<int>(textCols_.size()) - 1;
    }

    [[nodiscard]] int columnWidth(int column) const {
        if (isIconColumn(column)) {
            const int iconIndex = column - leadingTextCount();
            return iconCols_[static_cast<std::size_t>(iconIndex)].width;
        }
        const int textIndex = textIndexFor(column);
        if (textIndex < 0) return 120;
        return textCols_[static_cast<std::size_t>(textIndex)].width;
    }

    [[nodiscard]] std::optional<TSortColumn> sortColumnFor(int column) const {
        if (isIconColumn(column)) {
            const int iconIndex = column - leadingTextCount();
            return iconCols_[static_cast<std::size_t>(iconIndex)].sortColumn;
        }
        const int textIndex = textIndexFor(column);
        if (textIndex < 0) return std::nullopt;
        return textCols_[static_cast<std::size_t>(textIndex)].sortColumn;
    }

    void rebuildIconPixmaps() {
        iconNormal_.clear();
        iconSelected_.clear();
        const QByteArray normal = paletteTextHex().toUtf8();
        const QByteArray selected = paletteHighlightedTextHex().toUtf8();
        for (const auto& column : iconCols_) {
            iconNormal_.push_back(svgIconPixmap(column.svg, kFlagIconSize, normal.constData()));
            iconSelected_.push_back(
                svgIconPixmap(column.svg, kFlagIconSize, selected.constData()));
        }
    }

    void autoSizeAllColumns() {
        if (view_ == nullptr) return;
        for (int column = 0; column < columnCount(); ++column) {
            view_->resizeColumnToContents(column);
        }
    }

    void onHeaderClicked(int column) {
        const auto sortColumn = sortColumnFor(column);
        if (!sortColumn) return;
        auto it = nextDirByCol_.find(*sortColumn);
        const bool ascending = (it == nextDirByCol_.end()) ? true : it->second;
        nextDirByCol_[*sortColumn] = !ascending;
        activeSort_ = ActiveSort{*sortColumn, ascending};
        auto ids = selectedIds();
        std::optional<std::vector<std::uint32_t>> keepIds;
        if (!ids.empty()) keepIds = std::move(ids);
        sortBy(*sortColumn, ascending);
        rebuildRows(keepIds);
        if (view_ != nullptr) view_->setFocus();
    }

    [[nodiscard]] std::optional<std::vector<std::uint32_t>> keepIdsAfterReload(
        const std::vector<std::uint32_t>& previousIds, const std::vector<TCard>& incoming) const {
        std::unordered_set<std::uint32_t> incomingIds;
        incomingIds.reserve(incoming.size());
        for (const auto& card : incoming) incomingIds.insert(card.id);

        std::vector<std::uint32_t> stillThere;
        std::unordered_set<std::uint32_t> vanished;
        for (const std::uint32_t id : previousIds) {
            if (incomingIds.count(id) != 0) stillThere.push_back(id);
            else vanished.insert(id);
        }
        if (!stillThere.empty()) return stillThere;
        if (auto neighbor = neighborIdForVanished(vanished, incomingIds)) {
            return std::vector<std::uint32_t>{*neighbor};
        }
        return {};
    }

    [[nodiscard]] std::optional<std::uint32_t> neighborIdForVanished(
        const std::unordered_set<std::uint32_t>& vanished,
        const std::unordered_set<std::uint32_t>& incomingIds) const {
        std::vector<std::size_t> removedRows;
        for (std::size_t row = 0; row < filteredIndices_.size(); ++row) {
            const std::uint32_t id = cards_[filteredIndices_[row]].id;
            if (vanished.count(id) != 0) removedRows.push_back(row);
        }
        if (removedRows.empty()) return std::nullopt;
        auto idAt = [this](std::size_t row) { return cards_[filteredIndices_[row]].id; };
        const std::size_t top = removedRows.front();
        if (top > 0) {
            const std::uint32_t above = idAt(top - 1);
            if (incomingIds.count(above) != 0) return above;
        }
        std::unordered_set<std::size_t> removed(removedRows.begin(), removedRows.end());
        for (std::size_t row = 0; row < filteredIndices_.size(); ++row) {
            if (removed.count(row) != 0) continue;
            const std::uint32_t id = idAt(row);
            if (incomingIds.count(id) != 0) return id;
        }
        return std::nullopt;
    }

    void rebuildRows(std::optional<std::vector<std::uint32_t>> keepIds) {
        inRebuild_ = true;
        filteredIndices_.clear();
        filteredIndices_.reserve(cards_.size());
        for (std::size_t i = 0; i < cards_.size(); ++i) {
            if (matchesFilter(cards_[i], filter_)) filteredIndices_.push_back(i);
        }
        if (model_ != nullptr) model_->reload();

        std::unordered_set<std::uint32_t> keepSet;
        if (keepIds) keepSet.insert(keepIds->begin(), keepIds->end());

        QItemSelection selection;
        int firstRestored = -1;
        if (model_ != nullptr) {
            for (int row = 0; row < model_->rowCount(); ++row) {
                const TCard* card = cardForRow(row);
                if (card == nullptr || keepSet.count(card->id) == 0) continue;
                if (firstRestored < 0) firstRestored = row;
                const QModelIndex left = model_->index(row, 0);
                const QModelIndex right = model_->index(row, std::max(0, columnCount() - 1));
                selection.select(left, right);
            }
        }

        bool deferredInitialSelect = false;
        if (view_ != nullptr && view_->selectionModel() != nullptr) {
            view_->selectionModel()->clearSelection();
            if (!selection.isEmpty()) {
                view_->selectionModel()->select(selection, QItemSelectionModel::Select | QItemSelectionModel::Rows);
                if (firstRestored >= 0) {
                    view_->selectionModel()->setCurrentIndex(
                        model_->index(firstRestored, 0), QItemSelectionModel::NoUpdate);
                    view_->scrollTo(model_->index(firstRestored, 0));
                }
            } else if (!filteredIndices_.empty() && !keepIds.has_value()) {
                deferredInitialSelect = true;
                QTimer::singleShot(0, this, [this]() {
                    if (model_ == nullptr || model_->rowCount() <= 0) return;
                    if (firstSelectedRow() >= 0) return;
                    selectSingleRow(0, false);
                    emit cardSelectionChanged();
                });
            }
        }
        inRebuild_ = false;
        if (!deferredInitialSelect) emit cardSelectionChanged();
    }

    void selectSingleRow(int row, bool /*suppressFocus*/) {
        if (view_ == nullptr || model_ == nullptr) return;
        inRebuild_ = true;
        view_->selectionModel()->select(
            model_->index(row, 0),
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        view_->scrollTo(model_->index(row, 0));
        inRebuild_ = false;
        emit cardSelectionChanged();
    }

    [[nodiscard]] std::vector<int> selectedRows() const {
        std::vector<int> rows;
        if (view_ == nullptr || view_->selectionModel() == nullptr) return rows;
        const QModelIndexList indexes = view_->selectionModel()->selectedRows();
        rows.reserve(static_cast<std::size_t>(indexes.size()));
        for (const QModelIndex& index : indexes) rows.push_back(index.row());
        std::sort(rows.begin(), rows.end());
        return rows;
    }

    [[nodiscard]] int firstSelectedRow() const {
        const auto rows = selectedRows();
        return rows.empty() ? -1 : rows.front();
    }

    [[nodiscard]] const TCard* cardForRow(int row) const noexcept {
        if (row < 0) return nullptr;
        const auto index = static_cast<std::size_t>(row);
        if (index >= filteredIndices_.size()) return nullptr;
        const std::size_t source = filteredIndices_[index];
        if (source >= cards_.size()) return nullptr;
        return &cards_[source];
    }

    void copySelectedRowsToClipboard() {
        const auto cards = selectedCards();
        if (cards.empty() || textCols_.empty()) return;
        auto formatRow = [&](const TCard& card) {
            std::string line;
            auto appendCell = [&](std::string_view cell) {
                if (!line.empty()) line.push_back('\t');
                line.append(cell);
            };
            for (std::size_t i = 0; i + 1 < textCols_.size(); ++i) {
                appendCell(renderTextCell(card, i));
            }
            for (std::size_t i = 0; i < iconCols_.size(); ++i) {
                appendCell(isIconColumnSet(card, i) ? "true" : "false");
            }
            appendCell(renderTextCell(card, textCols_.size() - 1));
            return line;
        };
        std::string payload = formatRow(cards.front());
        for (std::size_t i = 1; i < cards.size(); ++i) {
            payload.push_back('\n');
            payload.append(formatRow(cards[i]));
        }
        if (auto* clipboard = QGuiApplication::clipboard()) {
            clipboard->setText(qUtf8(payload));
        }
        if (cards.size() == 1) emit statusMessage(QStringLiteral("Saved entry to clipboard"));
        else {
            emit statusMessage(
                QStringLiteral("Saved %1 entries to clipboard").arg(cards.size()));
        }
    }

    static constexpr int kFlagIconSize = 14;

    QTableView* view_{nullptr};
    CardTableModel* model_{nullptr};

    std::vector<TextColumnSpec> textCols_;
    std::vector<IconColumnSpec> iconCols_;
    std::vector<QPixmap> iconNormal_;
    std::vector<QPixmap> iconSelected_;

    bool autoSizedOnce_{false};
    std::vector<TCard> cards_;
    std::vector<std::size_t> filteredIndices_;
    std::string filter_;
    bool inRebuild_{false};

    struct ActiveSort {
        TSortColumn column;
        bool ascending;
    };
    std::map<TSortColumn, bool> nextDirByCol_;
    std::optional<ActiveSort> activeSort_;
};

}  // namespace ccm::ui
