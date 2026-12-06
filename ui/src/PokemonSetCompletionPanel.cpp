#include "ccm/ui/PokemonSetCompletionPanel.hpp"

#include "ccm/ui/SetProgressView.hpp"
#include "ccm/ui/UiText.hpp"

#include <QVBoxLayout>

namespace ccm::ui {

PokemonSetCompletionPanel::PokemonSetCompletionPanel(QWidget* parent,
                                                     PokemonSetCatalogService& catalogStore)
    : QWidget(parent), catalogStore_(catalogStore) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    view_ = new SetProgressView(this);
    layout->addWidget(view_);
    connect(view_, &SetProgressView::filtersChanged, this, [this]() { rebuild(); });
    connect(view_, &SetProgressView::rowActivated, this, [this](int index) {
        if (index < 0 || static_cast<std::size_t>(index) >= rows_.size()) return;
        const auto& row = rows_[static_cast<std::size_t>(index)];
        std::optional<Language> language;
        const int languageIndex = view_->secondFilterIndex();
        if (languageIndex >= 0 && static_cast<std::size_t>(languageIndex) < languages_.size()) {
            language = languages_[static_cast<std::size_t>(languageIndex)];
        }
        const auto entries = pokemonChecklistForSet(collection_, west_, asia_, row.region, row.setId, language);
        std::vector<ChecklistRow> lines;
        lines.reserve(entries.size());
        for (const auto& entry : entries) {
            lines.push_back({entry.setNo + "  —  " + entry.name, entry.owned});
        }
        view_->showChecklist(qUtf8(row.setName), lines);
    });
    reloadFromStore();
}

void PokemonSetCompletionPanel::setCollection(std::vector<PokemonCard> cards) {
    collection_ = std::move(cards);
    rebuild();
}

void PokemonSetCompletionPanel::reloadFromStore() {
    westLoaded_ = false;
    asiaLoaded_ = false;
    if (catalogStore_.exists(PokemonRegion::West)) {
        if (auto loaded = catalogStore_.load(PokemonRegion::West)) {
            west_ = std::move(loaded).value();
            westLoaded_ = true;
        }
    }
    if (catalogStore_.exists(PokemonRegion::Asia)) {
        if (auto loaded = catalogStore_.load(PokemonRegion::Asia)) {
            asia_ = std::move(loaded).value();
            asiaLoaded_ = true;
        }
    }
    rebuild();
}

void PokemonSetCompletionPanel::rebuild() {
    if (!westLoaded_ && !asiaLoaded_) {
        view_->showMessage(QStringLiteral(
            "Set checklists are not downloaded yet.\nRun Sets → Update Pokemon to enable Set Completion."));
        return;
    }
    regions_ = pokemonRegionsInCollection(collection_, west_, asia_);
    QStringList regionLabels;
    for (const auto region : regions_) regionLabels << qUtf8(to_string(region));
    const int regionIndex = view_->filterIndex();
    view_->setFilterChoices(QStringLiteral("All regions"), regionLabels, regionIndex);
    std::optional<PokemonRegion> regionFilter;
    const int chosenRegion = view_->filterIndex();
    if (chosenRegion >= 0 && static_cast<std::size_t>(chosenRegion) < regions_.size()) {
        regionFilter = regions_[static_cast<std::size_t>(chosenRegion)];
    }
    languages_ = pokemonLanguagesInCollection(collection_, regionFilter);
    QStringList languageLabels;
    for (const auto language : languages_) languageLabels << qUtf8(to_string(language));
    view_->setSecondFilter(QStringLiteral("All languages"), languageLabels, view_->secondFilterIndex());
    std::optional<Language> languageFilter;
    const int chosenLanguage = view_->secondFilterIndex();
    if (chosenLanguage >= 0 && static_cast<std::size_t>(chosenLanguage) < languages_.size()) {
        languageFilter = languages_[static_cast<std::size_t>(chosenLanguage)];
    }
    rows_ = computePokemonSetCompletion(collection_, west_, asia_, regionFilter, languageFilter);
    if (rows_.empty()) {
        view_->showMessage(QStringLiteral(
            "No Pokemon sets in progress yet.\nAdd cards on the Single Cards tab to track set completion here."));
        return;
    }
    std::vector<ProgressRow> tiles;
    tiles.reserve(rows_.size());
    for (const auto& row : rows_) {
        tiles.push_back({std::string(to_string(row.region)) + " · " + row.setName,
                         std::to_string(row.ownedUnique) + " / " + std::to_string(row.total) + "  (" +
                             std::to_string(row.percent()) + "%)",
                         row.percent()});
    }
    view_->setRows(tiles);
}

}  // namespace ccm::ui
