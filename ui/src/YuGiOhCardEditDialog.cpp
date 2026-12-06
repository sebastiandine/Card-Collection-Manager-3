#include "ccm/ui/YuGiOhCardEditDialog.hpp"

#include "ccm/ui/SwitchCtrl.hpp"
#include "ccm/ui/UiText.hpp"
#include "ccm/util/YuGiOhPrintingSlot.hpp"
#include "ccm/util/YuGiOhSetLookup.hpp"

#include <QApplication>
#include <QSignalBlocker>
#include <QTimer>

#include <algorithm>
#include <cctype>
#include <thread>
#include <unordered_set>

namespace ccm::ui {
namespace {
const char* const kRarityOptions[] = {
    "Common",
    "Rare",
    "Super Rare",
    "Ultra Rare",
    "Secret Rare",
    "Quarter Century Secret Rare",
    "Starlight Rare",
    "Collector's Rare",
    "Ghost Rare",
    "Ultimate Rare",
    "Platinum Secret Rare",
    "Prismatic Secret Rare",
};

std::string trimCopy(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.erase(text.begin());
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
    return text;
}
}  // namespace

YuGiOhCardEditDialog::YuGiOhCardEditDialog(QWidget* parent, ImageService& imageService,
                                           SetService& setService, CardPreviewService& cardPreview,
                                           EditMode mode, YuGiOhCard initial,
                                           const std::vector<Set>* preloadedSets)
    : BaseCardEditDialog<YuGiOhCard>(
          parent,
          mode == EditMode::Create ? QStringLiteral("Add Yu-Gi-Oh! Card")
                                   : QStringLiteral("Edit Yu-Gi-Oh! Card"),
          imageService, setService, mode, std::move(initial), Game::YuGiOh, preloadedSets),
      dialogMode_(mode),
      cardPreview_(cardPreview),
      variantFetchState_(std::make_shared<VariantFetchState>()) {
    buildAndPopulate();
    if (dialogMode_ == EditMode::Edit) scheduleDeferredVariantPrefetch();
}

YuGiOhCardEditDialog::~YuGiOhCardEditDialog() {
    if (variantFetchState_) variantFetchState_->alive.store(false);
}

void YuGiOhCardEditDialog::onCardLookupContextChanged() { clearCachedPrintVariants(); }

void YuGiOhCardEditDialog::buildFlagsRow(QHBoxLayout* flagsBox) {
    firstEdition_ = new QCheckBox(QStringLiteral("1. Edition"), this);
    signed_ = new QCheckBox(QStringLiteral("Signed"), this);
    altered_ = new QCheckBox(QStringLiteral("Altered"), this);
    flagsBox->addWidget(firstEdition_);
    flagsBox->addWidget(signed_);
    flagsBox->addWidget(altered_);
}

void YuGiOhCardEditDialog::customizeSetPickerRow(QHBoxLayout& row, QComboBox* combo) {
    auto* host = combo->parentWidget();
    setCodeRow_ = new QWidget(host);
    auto* inner = new QHBoxLayout(setCodeRow_);
    inner->setContentsMargins(0, 0, 0, 0);
    setCode_ = new QLineEdit(setCodeRow_);
    auto* detect = new QPushButton(QStringLiteral("Auto detect"), setCodeRow_);
    inner->addWidget(setCode_, 1);
    inner->addWidget(detect);
    setCodeRow_->hide();
    setModeHint_ = new QLabel(host);
    setSwitch_ = new SwitchCtrl(host);
    row.addWidget(combo, 1);
    row.addWidget(setCodeRow_, 1);
    row.addWidget(setModeHint_);
    row.addWidget(setSwitch_);
    if (availableSets().empty()) setSwitch_->setEnabled(false);
    connect(setSwitch_, &QAbstractButton::toggled, this, [this](bool on) { onSetRowSwitch(on); });
    connect(detect, &QPushButton::clicked, this, [this]() { onSetCodeAutoDetect(); });
    syncSetModeHint();
}

void YuGiOhCardEditDialog::appendExtraRows(QGridLayout* grid) {
    auto* setNoHost = new QWidget(this);
    auto* setNoRow = new QHBoxLayout(setNoHost);
    setNoRow->setContentsMargins(0, 0, 0, 0);
    setNo_ = new QLineEdit(setNoHost);
    autoSetNo_ = new QPushButton(QStringLiteral("Auto detect"), setNoHost);
    nextSetNo_ = new QPushButton(QStringLiteral("Next"), setNoHost);
    nextSetNo_->hide();
    setNoPreview_ = new QLabel(QStringLiteral("(n/a)"), setNoHost);
    setNoRow->addWidget(setNo_, 1);
    setNoRow->addWidget(autoSetNo_);
    setNoRow->addWidget(nextSetNo_);
    setNoRow->addWidget(setNoPreview_);

    auto* rarityHost = new QWidget(this);
    auto* rarityRow = new QHBoxLayout(rarityHost);
    rarityRow->setContentsMargins(0, 0, 0, 0);
    rarity_ = new QComboBox(rarityHost);
    for (const char* option : kRarityOptions) rarity_->addItem(qUtf8(option));
    autoRarity_ = new QPushButton(QStringLiteral("Auto detect"), rarityHost);
    nextRarity_ = new QPushButton(QStringLiteral("Next"), rarityHost);
    nextRarity_->hide();
    rarityRow->addWidget(rarity_, 1);
    rarityRow->addWidget(autoRarity_);
    rarityRow->addWidget(nextRarity_);

    appendRow(grid, QStringLiteral("Set #"), setNoHost);
    appendRow(grid, QStringLiteral("Rarity"), rarityHost);

    connect(setNo_, &QLineEdit::textEdited, this, [this]() {
        markSetNoLookupEdited();
        refreshSetNoFullPreview();
        if (!cachedVariants_.empty()) {
            rebuildVariantRingsFromCache();
            syncRingPositionsToControls();
            refreshVariantNextControls();
        }
    });
    connect(autoSetNo_, &QPushButton::clicked, this, [this]() {
        syncCardFromControls();
        const auto& card = constCard();
        if (card.set.id.empty()) {
            showMessage(this, QStringLiteral("Select a set first."), QStringLiteral("Auto detect"));
            return;
        }
        const std::string name = trimCopy(card.name);
        const std::string digits = setNo_ ? toUtf8(setNo_->text()) : std::string{};
        const bool nameEmpty = name.empty();
        const bool setNoEmpty = ygoCollectorDigitsFromInput(digits).empty();
        if (nameEmpty && setNoEmpty) {
            showMessage(this, QStringLiteral("Enter a card name or set number."),
                        QStringLiteral("Auto detect"));
            return;
        }
        if (shouldDetectBySetNo(nameEmpty, setNoEmpty)) {
            requestBySetNoAsync(variantFetchEpoch_, card.set.id, card.set.name, digits);
            return;
        }
        autoDetectFromApi(true, true);
    });
    connect(autoRarity_, &QPushButton::clicked, this, [this]() { autoDetectFromApi(false, true); });
    connect(nextSetNo_, &QPushButton::clicked, this, [this]() { stepSetNo(); });
    connect(nextRarity_, &QPushButton::clicked, this, [this]() { stepRarity(); });
    if (auto* combo = setComboControl()) {
        connect(combo, &QComboBox::activated, this, [this](int) { onSetSelectionApplied(); });
    }
}

void YuGiOhCardEditDialog::readExtraFromCard() {
    clearCachedPrintVariants();
    if (setNo_) setNo_->setText(qUtf8(extractSetNoNumeric(constCard().setNo)));
    applyRarityStringToChoice(constCard().rarity);
    if (firstEdition_) firstEdition_->setChecked(constCard().firstEdition);
    if (signed_) signed_->setChecked(constCard().signed_);
    if (altered_) altered_->setChecked(constCard().altered);
    refreshSetNoFullPreview();
}

void YuGiOhCardEditDialog::writeExtraToCard() {
    if (setNo_) mutableCard().setNo = composeFullSetNo(toUtf8(setNo_->text()));
    if (rarity_) mutableCard().rarity = toUtf8(rarity_->currentText());
    if (firstEdition_) mutableCard().firstEdition = firstEdition_->isChecked();
    if (signed_) mutableCard().signed_ = signed_->isChecked();
    if (altered_) mutableCard().altered = altered_->isChecked();
}

void YuGiOhCardEditDialog::clearCachedPrintVariants() {
    ++variantFetchEpoch_;
    cachedVariants_.clear();
    uniqueSetCodes_.clear();
    raritiesForCurrentSetCode_.clear();
    setCodeRingPos_ = 0;
    rarityRingPos_ = 0;
    refreshVariantNextControls();
}

void YuGiOhCardEditDialog::scheduleDeferredVariantPrefetch() {
    const unsigned epoch = variantFetchEpoch_;
    QTimer::singleShot(0, this, [this, epoch]() {
        if (epoch != variantFetchEpoch_ || !cachedVariants_.empty()) return;
        const auto& card = constCard();
        if (card.name.empty() || card.set.name.empty()) return;
        auto detected = cardPreview_.detectPrintVariants(Game::YuGiOh, card.name, card.set.name);
        if (!detected || epoch != variantFetchEpoch_) return;
        cachedVariants_ = std::move(detected).value();
        rebuildVariantRingsFromCache();
        syncRingPositionsToControls();
        refreshVariantNextControls();
    });
}

bool YuGiOhCardEditDialog::fetchAndCachePrintVariants() {
    syncCardFromControls();
    const auto& card = constCard();
    if (card.name.empty()) {
        showMessage(this, QStringLiteral("Enter a card name first."), QStringLiteral("Auto detect"));
        return false;
    }
    if (card.set.name.empty()) {
        showMessage(this, QStringLiteral("Select a set first."), QStringLiteral("Auto detect"));
        return false;
    }
    auto detected = cardPreview_.detectPrintVariants(Game::YuGiOh, card.name, card.set.name);
    if (!detected) {
        showMessage(this, "Auto detect failed: " + detected.error(), QStringLiteral("Auto detect"),
                    QMessageBox::Warning);
        return false;
    }
    cachedVariants_ = std::move(detected).value();
    return true;
}

void YuGiOhCardEditDialog::filterCachedVariantsForCardLanguage() {
    if (constCard().language != Language::English) return;
    const auto removed = std::remove_if(
        cachedVariants_.begin(), cachedVariants_.end(),
        [](const AutoDetectedPrint& print) { return ygoLikelyEuropeanRegionalSetCode(print.setNo); });
    cachedVariants_.erase(removed, cachedVariants_.end());
}

void YuGiOhCardEditDialog::rebuildVariantRingsFromCache() {
    syncCardFromControls();
    uniqueSetCodes_.clear();
    raritiesForCurrentSetCode_.clear();
    if (cachedVariants_.empty()) return;
    filterCachedVariantsForCardLanguage();
    std::unordered_set<std::string> seenSlots;
    for (const auto& print : cachedVariants_) {
        if (print.setNo.empty()) continue;
        const std::string digits = ygoCollectorDigitsOnly(print.setNo);
        if (digits.empty()) continue;
        const std::string slotKey = ygoAbbrevBeforeDash(print.setNo) + "|" + digits;
        if (!seenSlots.insert(slotKey).second) continue;
        uniqueSetCodes_.push_back(print.setNo);
    }
    const std::string full = currentFullSetNoFromControls();
    std::unordered_set<std::string> seenRarity;
    for (const auto& print : cachedVariants_) {
        if (!ygoPrintingSlotsMatch(print.setNo, full) || print.rarity.empty()) continue;
        if (seenRarity.insert(print.rarity).second) raritiesForCurrentSetCode_.push_back(print.rarity);
    }
}

void YuGiOhCardEditDialog::syncRingPositionsToControls() {
    const std::string full = currentFullSetNoFromControls();
    setCodeRingPos_ = 0;
    for (std::size_t i = 0; i < uniqueSetCodes_.size(); ++i) {
        if (ygoPrintingSlotsMatch(uniqueSetCodes_[i], full)) {
            setCodeRingPos_ = i;
            break;
        }
    }
    rarityRingPos_ = 0;
    if (rarity_) {
        const std::string current = toUtf8(rarity_->currentText());
        for (std::size_t i = 0; i < raritiesForCurrentSetCode_.size(); ++i) {
            if (raritiesForCurrentSetCode_[i] == current) {
                rarityRingPos_ = i;
                break;
            }
        }
    }
}

void YuGiOhCardEditDialog::applyRarityStringToChoice(const std::string& rarity) {
    if (rarity_ == nullptr) return;
    int index = rarity_->findText(qUtf8(rarity));
    if (index < 0 && !rarity.empty()) {
        rarity_->addItem(qUtf8(rarity));
        index = rarity_->count() - 1;
    }
    if (index >= 0) rarity_->setCurrentIndex(index);
}

std::string YuGiOhCardEditDialog::currentFullSetNoFromControls() const {
    if (setNo_ == nullptr) return {};
    return composeFullSetNo(toUtf8(setNo_->text()));
}

void YuGiOhCardEditDialog::refreshVariantNextControls() {
    if (nextSetNo_ == nullptr || nextRarity_ == nullptr) return;
    nextSetNo_->setVisible(uniqueSetCodes_.size() > 1);
    nextRarity_->setVisible(raritiesForCurrentSetCode_.size() > 1);
}

void YuGiOhCardEditDialog::requestBySetNoAsync(unsigned capturedEpoch, std::string setId,
                                               std::string setName, std::string setNo) {
    if (capturedEpoch != variantFetchEpoch_) return;
    if (autoSetNo_) autoSetNo_->setEnabled(false);
    auto state = variantFetchState_;
    CardPreviewService* service = &cardPreview_;
    std::thread([state, service, this, capturedEpoch, setId = std::move(setId),
                 setName = std::move(setName), setNo = std::move(setNo)]() {
        auto detected = service->detectVariantsBySetNo(Game::YuGiOh, setId, setNo);
        if (!detected && !setName.empty() && setName != setId) {
            detected = service->detectVariantsBySetNo(Game::YuGiOh, setName, setNo);
        }
        QMetaObject::invokeMethod(
            QApplication::instance(),
            [state, this, capturedEpoch, detected = std::move(detected)]() mutable {
                if (!state->alive.load()) return;
                applyReverseDetectedList(capturedEpoch, std::move(detected));
            },
            Qt::QueuedConnection);
    }).detach();
}

void YuGiOhCardEditDialog::applyReverseDetectedList(
    unsigned capturedEpoch, Result<std::vector<AutoDetectedPrint>> detected) {
    if (capturedEpoch != variantFetchEpoch_) return;
    if (autoSetNo_) autoSetNo_->setEnabled(true);
    if (!detected) {
        showMessage(this, "Auto detect failed: " + detected.error(), QStringLiteral("Auto detect"),
                    QMessageBox::Warning);
        return;
    }
    if (detected.value().empty()) {
        showMessage(this, QStringLiteral("No matching Yu-Gi-Oh! card found."),
                    QStringLiteral("Auto detect"));
        return;
    }
    cachedVariants_ = std::move(detected).value();
    const auto& print = cachedVariants_.front();
    if (auto* name = nameControl(); name != nullptr && !print.name.empty()) {
        name->setText(qUtf8(print.name));
    }
    if (setNo_ && !print.setNo.empty()) setNo_->setText(qUtf8(extractSetNoNumeric(print.setNo)));
    if (!print.rarity.empty()) applyRarityStringToChoice(print.rarity);
    rebuildVariantRingsFromCache();
    syncRingPositionsToControls();
    refreshSetNoFullPreview();
    refreshVariantNextControls();
}

void YuGiOhCardEditDialog::stepSetNo() {
    if (uniqueSetCodes_.size() <= 1) return;
    setCodeRingPos_ = (setCodeRingPos_ + 1) % uniqueSetCodes_.size();
    const std::string& code = uniqueSetCodes_[setCodeRingPos_];
    if (setNo_) setNo_->setText(qUtf8(extractSetNoNumeric(code)));
    for (const auto& print : cachedVariants_) {
        if (print.setNo == code) {
            applyRarityStringToChoice(print.rarity);
            break;
        }
    }
    rebuildVariantRingsFromCache();
    syncRingPositionsToControls();
    refreshSetNoFullPreview();
    refreshVariantNextControls();
}

void YuGiOhCardEditDialog::stepRarity() {
    if (raritiesForCurrentSetCode_.size() <= 1) return;
    rarityRingPos_ = (rarityRingPos_ + 1) % raritiesForCurrentSetCode_.size();
    applyRarityStringToChoice(raritiesForCurrentSetCode_[rarityRingPos_]);
    refreshVariantNextControls();
}

void YuGiOhCardEditDialog::autoDetectFromApi(bool fillSetNo, bool fillRarity) {
    if (!fetchAndCachePrintVariants()) return;
    if (fillSetNo && setNo_ && !cachedVariants_.empty()) {
        const auto& print = cachedVariants_.front();
        setNo_->setText(qUtf8(extractSetNoNumeric(print.setNo)));
        if (fillRarity) applyRarityStringToChoice(print.rarity);
    } else if (fillRarity) {
        const std::string full = currentFullSetNoFromControls();
        bool applied = false;
        for (const auto& print : cachedVariants_) {
            if (ygoPrintingSlotsMatch(print.setNo, full)) {
                applyRarityStringToChoice(print.rarity);
                applied = true;
                break;
            }
        }
        if (!applied && !cachedVariants_.empty()) applyRarityStringToChoice(cachedVariants_.front().rarity);
    }
    rebuildVariantRingsFromCache();
    syncRingPositionsToControls();
    refreshSetNoFullPreview();
    refreshVariantNextControls();
}

void YuGiOhCardEditDialog::onSetSelectionApplied() {
    clearCachedPrintVariants();
    refreshSetNoFullPreview();
    scheduleDeferredVariantPrefetch();
}

void YuGiOhCardEditDialog::syncSetModeHint() {
    if (setModeHint_ == nullptr || setSwitch_ == nullptr) return;
    setModeHint_->setText(setSwitch_->isChecked() ? QStringLiteral("Set name")
                                                  : QStringLiteral("Set code"));
}

void YuGiOhCardEditDialog::onSetRowSwitch(bool codeMode) {
    syncSetModeHint();
    if (auto* combo = setComboControl()) combo->setVisible(!codeMode);
    if (setCodeRow_) setCodeRow_->setVisible(codeMode);
}

void YuGiOhCardEditDialog::onSetCodeAutoDetect() {
    const auto& sets = availableSets();
    if (sets.empty()) {
        showMessage(this, QStringLiteral("No sets are cached. Use Sets > Update Yu-Gi-Oh! first."),
                    QStringLiteral("Set code"));
        return;
    }
    const auto lookup = lookupYuGiOhSetByShorthand(toUtf8(setCode_->text()), sets);
    using Kind = YuGiOhSetShorthandLookup::Kind;
    if (lookup.kind == Kind::NotFound) {
        showMessage(this,
                    QStringLiteral("No set matches that code. Check the code spelling or use "
                                   "Sets > Update Yu-Gi-Oh! to refresh the list."),
                    QStringLiteral("Set code"));
        return;
    }
    if (lookup.kind == Kind::Ambiguous) {
        showMessage(this,
                    QStringLiteral("Multiple cached sets match that code. Refresh the set list or "
                                   "pick the set from the list."),
                    QStringLiteral("Set code"));
        return;
    }
    applySetSelectionByIndex(lookup.index);
    QSignalBlocker block(setSwitch_);
    setSwitch_->setChecked(false);
    onSetRowSwitch(false);
}

std::string YuGiOhCardEditDialog::extractSetNoNumeric(std::string_view fullSetNo) const {
    std::string digits;
    for (char ch : fullSetNo) {
        if (std::isdigit(static_cast<unsigned char>(ch))) digits.push_back(ch);
    }
    return digits;
}

std::string YuGiOhCardEditDialog::composeFullSetNo(std::string_view numericRaw) const {
    std::string numeric;
    for (char ch : numericRaw) {
        if (std::isdigit(static_cast<unsigned char>(ch))) numeric.push_back(ch);
    }
    const Set* set = selectedSetFromControls();
    if (set == nullptr || set->id.empty() || numeric.empty()) return numeric;
    return set->id + "-" + numeric;
}

void YuGiOhCardEditDialog::refreshSetNoFullPreview() {
    if (setNoPreview_ == nullptr || setNo_ == nullptr) return;
    const std::string full = composeFullSetNo(toUtf8(setNo_->text()));
    setNoPreview_->setText(full.empty() ? QStringLiteral("(n/a)") : qUtf8(full));
}

}  // namespace ccm::ui
