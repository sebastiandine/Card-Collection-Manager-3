#include "ccm/ui/PokemonCardEditDialog.hpp"

#include "ccm/games/pokemonjp/JapanesePokemonCardPreviewSource.hpp"
#include "ccm/ui/SwitchCtrl.hpp"
#include "ccm/ui/UiText.hpp"
#include "ccm/ui/VariantImagePreviewDialog.hpp"

#include <QApplication>
#include <QSignalBlocker>
#include <QTimer>

#include <cctype>
#include <thread>
#include <unordered_set>

namespace ccm::ui {
namespace {
constexpr const char* kUnnumberedPromoSetId = "UnnumberedPromo";
constexpr const char* kJapanesePokemonCardBackUrl =
    "https://archives.bulbagarden.net/media/upload/2/2a/TCG_Card_Back_Japanese.jpg";
const std::vector<Set> kEmptySets;

bool languageAllowedForRegion(Language language, PokemonRegion region) {
    for (const auto allowed : languagesForPokemonRegion(region)) {
        if (allowed == language) return true;
    }
    return false;
}

std::string trimCopy(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.erase(text.begin());
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
    return text;
}
}  // namespace

PokemonCardEditDialog::PokemonCardEditDialog(QWidget* parent, ImageService& imageService,
                                             SetService& setService, CardPreviewService& cardPreview,
                                             EditMode mode, PokemonCard initial,
                                             const std::vector<Set>* westSets,
                                             const std::vector<Set>* asiaSets)
    : BaseCardEditDialog<PokemonCard>(
          parent,
          mode == EditMode::Create ? QStringLiteral("Add Pokemon Card")
                                   : QStringLiteral("Edit Pokemon Card"),
          imageService, setService, mode, PokemonCard{}, Game::Pokemon, nullptr),
      dialogMode_(mode),
      cardPreview_(cardPreview),
      westSets_(westSets),
      asiaSets_(asiaSets),
      variantFetchState_(std::make_shared<VariantFetchState>()) {
    const PokemonRegion region = initial.region;
    mutableCard() = std::move(initial);
    setPreloadedSetsPointer(region == PokemonRegion::Asia ? asiaSets_ : westSets_);
    buildAndPopulate();
    refreshSetNoRowMode();
    if (dialogMode_ == EditMode::Edit) scheduleDeferredVariantPrefetch();
}

PokemonCardEditDialog::~PokemonCardEditDialog() {
    if (variantFetchState_) variantFetchState_->alive.store(false);
    if (unnumberedPreview_ != nullptr) unnumberedPreview_->close();
}

PokemonRegion PokemonCardEditDialog::currentRegion() const noexcept { return constCard().region; }

Game PokemonCardEditDialog::backendGame() const noexcept {
    return pokemonBackendGame(currentRegion());
}

std::span<const Language> PokemonCardEditDialog::languagesForChoice() const {
    return languagesForPokemonRegion(currentRegion());
}

void PokemonCardEditDialog::onCardLookupContextChanged() { clearCachedPrintVariants(); }

void PokemonCardEditDialog::appendPreSetRows(QGridLayout* grid) {
    auto* host = new QWidget(this);
    auto* row = new QHBoxLayout(host);
    row->setContentsMargins(0, 0, 0, 0);
    regionSwitch_ = new SwitchCtrl(host);
    regionSwitch_->setChecked(constCard().region == PokemonRegion::Asia);
    row->addWidget(new QLabel(QStringLiteral("West"), host));
    row->addWidget(regionSwitch_);
    row->addWidget(new QLabel(QStringLiteral("Asia"), host));
    row->addStretch(1);
    connect(regionSwitch_, &QAbstractButton::toggled, this, [this](bool asia) {
        applyRegion(asia ? PokemonRegion::Asia : PokemonRegion::West, true);
    });
    appendRow(grid, QStringLiteral("Region"), host);
}

void PokemonCardEditDialog::buildFlagsRow(QHBoxLayout* flagsBox) {
    holo_ = new QCheckBox(QStringLiteral("Holo"), this);
    firstEdition_ = new QCheckBox(QStringLiteral("1. Edition"), this);
    signed_ = new QCheckBox(QStringLiteral("Signed"), this);
    altered_ = new QCheckBox(QStringLiteral("Altered"), this);
    flagsBox->addWidget(holo_);
    flagsBox->addWidget(firstEdition_);
    flagsBox->addWidget(signed_);
    flagsBox->addWidget(altered_);
}

void PokemonCardEditDialog::appendExtraRows(QGridLayout* grid) {
    setNoLabel_ = new QLabel(QStringLiteral("Set #"), this);
    auto* host = new QWidget(this);
    auto* row = new QHBoxLayout(host);
    row->setContentsMargins(0, 0, 0, 0);
    setNo_ = new QLineEdit(host);
    autoSetNo_ = new QPushButton(QStringLiteral("Auto detect"), host);
    nextSetNo_ = new QPushButton(QStringLiteral("Next"), host);
    nextSetNo_->hide();
    row->addWidget(setNo_, 1);
    row->addWidget(autoSetNo_);
    row->addWidget(nextSetNo_);
    const int line = grid->rowCount();
    grid->addWidget(setNoLabel_, line, 0);
    grid->addWidget(host, line, 1);
    connect(setNo_, &QLineEdit::textEdited, this, [this]() { markSetNoLookupEdited(); });
    connect(autoSetNo_, &QPushButton::clicked, this, [this]() { autoDetectFromApi(); });
    connect(nextSetNo_, &QPushButton::clicked, this, [this]() { stepVariantRing(1); });
    if (auto* combo = setComboControl()) {
        connect(combo, &QComboBox::activated, this, [this](int) {
            clearCachedPrintVariants();
            refreshSetNoRowMode();
            scheduleDeferredVariantPrefetch();
        });
    }
}

void PokemonCardEditDialog::applyRegion(PokemonRegion region, bool clearSetIfMissing) {
    mutableCard().region = region;
    if (!languageAllowedForRegion(mutableCard().language, region)) {
        mutableCard().language = defaultLanguageForPokemonRegion(region);
    }
    const std::vector<Set>* sets = region == PokemonRegion::Asia
                                       ? (asiaSets_ != nullptr ? asiaSets_ : &kEmptySets)
                                       : (westSets_ != nullptr ? westSets_ : &kEmptySets);
    setPreloadedSetsPointer(sets);
    const std::string previous = mutableCard().set.id;
    bool stillValid = false;
    for (const auto& set : availableSets()) {
        if (set.id == previous) {
            stillValid = true;
            mutableCard().set = set;
            break;
        }
    }
    if (clearSetIfMissing && !stillValid) {
        mutableCard().set = Set{};
        mutableCard().setNo.clear();
        selectedSetNo_.clear();
        if (setNo_) setNo_->clear();
    }
    refreshSetAndLanguageChoices();
    clearCachedPrintVariants();
    refreshSetNoRowMode();
    scheduleDeferredVariantPrefetch();
}

std::string PokemonCardEditDialog::normalizedStoredSetNo(std::string_view setNo) {
    return JapanesePokemonCardPreviewSource::normalizeLocalId(setNo);
}

bool PokemonCardEditDialog::isUnnumberedPromoSelected() const {
    if (currentRegion() != PokemonRegion::Asia) return false;
    if (const auto* set = selectedSetFromControls()) return set->id == kUnnumberedPromoSetId;
    return constCard().set.id == kUnnumberedPromoSetId;
}

std::string PokemonCardEditDialog::currentRingSetNo() const {
    if (!uniqueSetNos_.empty() && setNoRingPos_ < uniqueSetNos_.size()) return uniqueSetNos_[setNoRingPos_];
    return selectedSetNo_;
}

void PokemonCardEditDialog::refreshSetNoRowMode() {
    const bool unnumbered = isUnnumberedPromoSelected();
    if (setNoLabel_) setNoLabel_->setText(unnumbered ? QStringLiteral("Print") : QStringLiteral("Set #"));
    if (setNo_) {
        setNo_->setVisible(!unnumbered);
        if (!unnumbered && !selectedSetNo_.empty()) setNo_->setText(qUtf8(selectedSetNo_));
    }
    if (!unnumbered && unnumberedPreview_ != nullptr) {
        unnumberedPreview_->close();
        unnumberedPreview_ = nullptr;
    }
}

void PokemonCardEditDialog::readExtraFromCard() {
    clearCachedPrintVariants();
    selectedSetNo_ = normalizedStoredSetNo(constCard().setNo);
    if (setNo_) setNo_->setText(qUtf8(selectedSetNo_));
    if (holo_) holo_->setChecked(constCard().holo);
    if (firstEdition_) firstEdition_->setChecked(constCard().firstEdition);
    if (signed_) signed_->setChecked(constCard().signed_);
    if (altered_) altered_->setChecked(constCard().altered);
    if (regionSwitch_) {
        QSignalBlocker block(regionSwitch_);
        regionSwitch_->setChecked(constCard().region == PokemonRegion::Asia);
    }
    refreshSetNoRowMode();
}

void PokemonCardEditDialog::writeExtraToCard() {
    mutableCard().region =
        (regionSwitch_ && regionSwitch_->isChecked()) ? PokemonRegion::Asia : PokemonRegion::West;
    if (isUnnumberedPromoSelected()) {
        mutableCard().setNo = normalizedStoredSetNo(selectedSetNo_);
    } else if (setNo_) {
        selectedSetNo_ = normalizedStoredSetNo(toUtf8(setNo_->text()));
        mutableCard().setNo = selectedSetNo_;
    }
    if (holo_) mutableCard().holo = holo_->isChecked();
    if (firstEdition_) mutableCard().firstEdition = firstEdition_->isChecked();
    if (signed_) mutableCard().signed_ = signed_->isChecked();
    if (altered_) mutableCard().altered = altered_->isChecked();
}

void PokemonCardEditDialog::clearCachedPrintVariants() {
    ++variantFetchEpoch_;
    ++previewFetchEpoch_;
    cachedVariants_.clear();
    uniqueSetNos_.clear();
    setNoRingPos_ = 0;
    if (unnumberedPreview_ != nullptr) {
        unnumberedPreview_->close();
        unnumberedPreview_ = nullptr;
    }
    refreshVariantNextControls();
}

void PokemonCardEditDialog::scheduleDeferredVariantPrefetch() {
    const unsigned epoch = variantFetchEpoch_;
    QTimer::singleShot(0, this, [this, epoch]() {
        if (epoch != variantFetchEpoch_ || !cachedVariants_.empty()) return;
        const auto& card = constCard();
        if (card.name.empty() || card.set.id.empty()) return;
        requestVariantsAsync(epoch, card.name, card.set.id, false, false);
    });
}

void PokemonCardEditDialog::requestVariantsAsync(unsigned epoch, std::string name, std::string setId,
                                                 bool fillSetNo, bool showFailure) {
    if (epoch != variantFetchEpoch_) return;
    if (fillSetNo && autoSetNo_) autoSetNo_->setEnabled(false);
    auto state = variantFetchState_;
    CardPreviewService* service = &cardPreview_;
    const Game game = backendGame();
    std::thread([state, service, this, epoch, name = std::move(name), setId = std::move(setId),
                 fillSetNo, showFailure, game]() {
        auto detected = service->detectPrintVariants(game, name, setId);
        QMetaObject::invokeMethod(
            QApplication::instance(),
            [state, this, epoch, detected = std::move(detected), fillSetNo, showFailure]() mutable {
                if (!state->alive.load()) return;
                applyDetectedVariants(epoch, std::move(detected), fillSetNo, false, showFailure);
            },
            Qt::QueuedConnection);
    }).detach();
}

void PokemonCardEditDialog::requestBySetNoAsync(unsigned epoch, std::string setId, std::string setNo,
                                                bool showFailure) {
    if (epoch != variantFetchEpoch_) return;
    if (showFailure && autoSetNo_) autoSetNo_->setEnabled(false);
    auto state = variantFetchState_;
    CardPreviewService* service = &cardPreview_;
    const Game game = backendGame();
    std::thread([state, service, this, epoch, setId = std::move(setId), setNo = std::move(setNo),
                 showFailure, game]() {
        auto detected = service->detectVariantsBySetNo(game, setId, setNo);
        QMetaObject::invokeMethod(
            QApplication::instance(),
            [state, this, epoch, detected = std::move(detected), showFailure]() mutable {
                if (!state->alive.load()) return;
                applyDetectedVariants(epoch, std::move(detected), true, true, showFailure);
            },
            Qt::QueuedConnection);
    }).detach();
}

void PokemonCardEditDialog::applyDetectedVariants(unsigned epoch,
                                                  Result<std::vector<AutoDetectedPrint>> detected,
                                                  bool fillSetNo, bool fillName, bool showFailure) {
    if (epoch != variantFetchEpoch_) return;
    if ((fillSetNo || fillName) && autoSetNo_) autoSetNo_->setEnabled(true);
    if (!detected) {
        if (showFailure) {
            showMessage(this, "Auto detect failed: " + detected.error(), QStringLiteral("Auto detect"),
                        QMessageBox::Warning);
        }
        return;
    }
    cachedVariants_ = std::move(detected).value();
    if (!cachedVariants_.empty()) {
        const auto& first = cachedVariants_.front();
        if (fillName && !first.name.empty() && nameControl() != nullptr) {
            nameControl()->setText(qUtf8(first.name));
        }
        if (fillSetNo) {
            selectedSetNo_ = normalizedStoredSetNo(first.setNo);
            if (setNo_ && setNo_->isVisible()) setNo_->setText(qUtf8(selectedSetNo_));
        }
    }
    rebuildVariantRingFromCache();
    refreshVariantNextControls();
    if (isUnnumberedPromoSelected() && !uniqueSetNos_.empty()) refreshUnnumberedPreview();
}

void PokemonCardEditDialog::rebuildVariantRingFromCache() {
    uniqueSetNos_.clear();
    std::unordered_set<std::string> seen;
    for (const auto& print : cachedVariants_) {
        if (print.setNo.empty() || !seen.insert(print.setNo).second) continue;
        uniqueSetNos_.push_back(print.setNo);
    }
    const std::string current = isUnnumberedPromoSelected()
                                    ? normalizedStoredSetNo(selectedSetNo_)
                                    : normalizedStoredSetNo(setNo_ ? toUtf8(setNo_->text()) : selectedSetNo_);
    setNoRingPos_ = 0;
    for (std::size_t i = 0; i < uniqueSetNos_.size(); ++i) {
        if (uniqueSetNos_[i] == current) {
            setNoRingPos_ = i;
            break;
        }
    }
}

void PokemonCardEditDialog::refreshVariantNextControls() {
    if (nextSetNo_ == nullptr) return;
    const bool show = uniqueSetNos_.size() > 1;
    nextSetNo_->setVisible(show);
    if (!show) {
        nextSetNo_->setText(QStringLiteral("Next"));
        return;
    }
    if (isUnnumberedPromoSelected()) {
        nextSetNo_->setText(QStringLiteral("Next (%1/%2)")
                                .arg(setNoRingPos_ + 1)
                                .arg(uniqueSetNos_.size()));
    } else {
        nextSetNo_->setText(QStringLiteral("Next (%1)").arg(qUtf8(currentRingSetNo())));
    }
}

void PokemonCardEditDialog::stepVariantRing(int delta) {
    if (uniqueSetNos_.size() <= 1 || delta == 0) return;
    const int count = static_cast<int>(uniqueSetNos_.size());
    int pos = static_cast<int>(setNoRingPos_) + delta;
    pos %= count;
    if (pos < 0) pos += count;
    setNoRingPos_ = static_cast<std::size_t>(pos);
    selectedSetNo_ = normalizedStoredSetNo(uniqueSetNos_[setNoRingPos_]);
    if (setNo_ && setNo_->isVisible()) setNo_->setText(qUtf8(selectedSetNo_));
    refreshVariantNextControls();
    if (isUnnumberedPromoSelected()) refreshUnnumberedPreview();
}

void PokemonCardEditDialog::autoDetectFromApi() {
    syncCardFromControls();
    const auto& card = constCard();
    if (card.set.id.empty()) {
        showMessage(this, QStringLiteral("Select a set first."), QStringLiteral("Auto detect"));
        return;
    }
    const std::string name = trimCopy(card.name);
    const std::string setNo = isUnnumberedPromoSelected()
                                  ? normalizedStoredSetNo(selectedSetNo_)
                                  : normalizedStoredSetNo(setNo_ ? toUtf8(setNo_->text()) : selectedSetNo_);
    if (name.empty() && setNo.empty()) {
        showMessage(this, QStringLiteral("Enter a card name or set number."),
                    QStringLiteral("Auto detect"));
        return;
    }
    if (shouldDetectBySetNo(name.empty(), setNo.empty())) {
        requestBySetNoAsync(variantFetchEpoch_, card.set.id, setNo, true);
        return;
    }
    requestVariantsAsync(variantFetchEpoch_, name, card.set.id, true, true);
}

void PokemonCardEditDialog::ensureUnnumberedPreviewOpen() {
    if (!isUnnumberedPromoSelected()) return;
    if (unnumberedPreview_ == nullptr) {
        unnumberedPreview_ = new VariantImagePreviewDialog(this);
        connect(unnumberedPreview_, &VariantImagePreviewDialog::previousRequested, this,
                [this]() { stepVariantRing(-1); });
        connect(unnumberedPreview_, &VariantImagePreviewDialog::nextRequested, this,
                [this]() { stepVariantRing(1); });
        connect(unnumberedPreview_, &QDialog::finished, this, [this]() { unnumberedPreview_ = nullptr; });
        unnumberedPreview_->show();
        unnumberedPreview_->repositionBesideParent();
    }
    unnumberedPreview_->setNavigationEnabled(uniqueSetNos_.size() > 1);
}

void PokemonCardEditDialog::refreshUnnumberedPreview() {
    if (!isUnnumberedPromoSelected() || uniqueSetNos_.empty()) return;
    ensureUnnumberedPreviewOpen();
    if (unnumberedPreview_ == nullptr) return;
    syncCardFromControls();
    const auto& card = constCard();
    const std::string setNo = currentRingSetNo();
    unnumberedPreview_->setCaption(
        QStringLiteral("%1  (%2/%3)").arg(qUtf8(card.name)).arg(setNoRingPos_ + 1).arg(uniqueSetNos_.size()));
    if (card.name.empty() || setNo.empty()) {
        unnumberedPreview_->clearImage();
        return;
    }
    const unsigned epoch = ++previewFetchEpoch_;
    auto state = variantFetchState_;
    CardPreviewService* service = &cardPreview_;
    std::thread([state, service, this, epoch, name = card.name, setNo]() {
        auto bytes = service->fetchPreviewBytes(Game::JapanesePokemon, name, kUnnumberedPromoSetId, setNo);
        std::string payload;
        bool usedFallback = false;
        if (bytes) payload = std::move(bytes).value();
        else if (auto fallback = service->fetchImageBytesByUrl(kJapanesePokemonCardBackUrl)) {
            payload = std::move(fallback).value();
            usedFallback = true;
        }
        QMetaObject::invokeMethod(
            QApplication::instance(),
            [state, this, epoch, payload = std::move(payload), name, usedFallback]() {
                if (!state->alive.load() || epoch != previewFetchEpoch_ || unnumberedPreview_ == nullptr) {
                    return;
                }
                unnumberedPreview_->setImageBytes(payload);
                if (usedFallback) {
                    unnumberedPreview_->setCaption(qUtf8(name) + QStringLiteral(" — preview unavailable"));
                }
            },
            Qt::QueuedConnection);
    }).detach();
}

}  // namespace ccm::ui
