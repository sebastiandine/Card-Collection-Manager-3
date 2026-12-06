#include "ccm/ui/DigiBattle99SetCompletionPanel.hpp"

#include "ccm/ui/SetProgressView.hpp"
#include "ccm/ui/UiText.hpp"

#include <QVBoxLayout>

namespace ccm::ui {

DigiBattle99SetCompletionPanel::DigiBattle99SetCompletionPanel(QWidget* parent,
                                                               DigiBattle99SetCatalogService& catalogStore)
    : QWidget(parent), catalogStore_(catalogStore) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    view_ = new SetProgressView(this);
    layout->addWidget(view_);
    view_->clearSecondFilter();
    connect(view_, &SetProgressView::filtersChanged, this, [this]() { rebuild(); });
    connect(view_, &SetProgressView::rowActivated, this, [this](int index) {
        if (index < 0 || static_cast<std::size_t>(index) >= rows_.size()) return;
        const auto& row = rows_[static_cast<std::size_t>(index)];
        std::optional<Language> language;
        const int languageIndex = view_->filterIndex();
        if (languageIndex >= 0 && static_cast<std::size_t>(languageIndex) < languages_.size()) {
            language = languages_[static_cast<std::size_t>(languageIndex)];
        }
        const auto entries = digiBattle99ChecklistForSet(collection_, catalog_, row.setId, language);
        std::vector<ChecklistRow> lines;
        for (const auto& entry : entries) {
            lines.push_back({entry.setNo + "  —  " + entry.name, entry.owned});
        }
        view_->showChecklist(qUtf8(row.setName), lines);
    });
    reloadFromStore();
}

void DigiBattle99SetCompletionPanel::setCollection(std::vector<DigiBattle99Card> cards) {
    collection_ = std::move(cards);
    rebuild();
}

void DigiBattle99SetCompletionPanel::reloadFromStore() {
    loaded_ = false;
    if (catalogStore_.exists()) {
        if (auto loaded = catalogStore_.load()) {
            catalog_ = std::move(loaded).value();
            loaded_ = true;
        }
    }
    rebuild();
}

void DigiBattle99SetCompletionPanel::rebuild() {
    if (!loaded_) {
        view_->showMessage(QStringLiteral(
            "Set checklists are not downloaded yet.\nRun Sets → Update Digimon (Digi-Battle)."));
        return;
    }
    languages_ = digiBattle99LanguagesInCollection(collection_);
    QStringList labels;
    for (const auto language : languages_) labels << qUtf8(to_string(language));
    view_->setFilterChoices(QStringLiteral("All languages"), labels, view_->filterIndex());
    std::optional<Language> language;
    const int chosen = view_->filterIndex();
    if (chosen >= 0 && static_cast<std::size_t>(chosen) < languages_.size()) {
        language = languages_[static_cast<std::size_t>(chosen)];
    }
    rows_ = computeDigiBattle99SetCompletion(collection_, catalog_, language);
    if (rows_.empty()) {
        view_->showMessage(QStringLiteral("No Digimon sets in progress yet."));
        return;
    }
    std::vector<ProgressRow> tiles;
    for (const auto& row : rows_) {
        tiles.push_back({row.setName,
                         std::to_string(row.ownedUnique) + " / " + std::to_string(row.total) + "  (" +
                             std::to_string(row.percent()) + "%)",
                         row.percent()});
    }
    view_->setRows(tiles);
}

}  // namespace ccm::ui
