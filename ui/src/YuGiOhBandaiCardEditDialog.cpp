#include "ccm/ui/YuGiOhBandaiCardEditDialog.hpp"

#include "ccm/games/yugiohbandai/YuGiOhBandaiSetSource.hpp"
#include "ccm/ui/UiText.hpp"

#include <QApplication>

#include <cctype>
#include <thread>

namespace ccm::ui {
namespace {
const char* const kRarities[] = {"Common", "Rare", "Holo Seal"};

std::string trimCopy(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.erase(text.begin());
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
    return text;
}
}  // namespace

YuGiOhBandaiCardEditDialog::YuGiOhBandaiCardEditDialog(
    QWidget* parent, ImageService& imageService, SetService& setService, CardPreviewService& cardPreview,
    EditMode mode, YuGiOhBandaiCard initial, const std::vector<Set>* preloadedSets)
    : BaseCardEditDialog<YuGiOhBandaiCard>(
          parent,
          mode == EditMode::Create ? QStringLiteral("Add Yu-Gi-Oh! (Bandai) Card")
                                   : QStringLiteral("Edit Yu-Gi-Oh! (Bandai) Card"),
          imageService, setService, mode, std::move(initial), Game::YuGiOhBandai, preloadedSets),
      cardPreview_(cardPreview),
      state_(std::make_shared<State>()) {
    buildAndPopulate();
}

YuGiOhBandaiCardEditDialog::~YuGiOhBandaiCardEditDialog() {
    if (state_) state_->alive.store(false);
}

std::span<const Language> YuGiOhBandaiCardEditDialog::languagesForChoice() const {
    static constexpr Language kLangs[] = {Language::Japanese, Language::English};
    return kLangs;
}

void YuGiOhBandaiCardEditDialog::onCardLookupContextChanged() {
    cached_.clear();
    ring_ = 0;
    if (next_) next_->hide();
}

bool YuGiOhBandaiCardEditDialog::validateExtraFields() {
    const std::string setNo = YuGiOhBandaiSetSource::normalizeCardNumber(constCard().setNo);
    if (!setNo.empty()) return true;
    showMessage(this,
                QStringLiteral("Set number (No.) is required for set completion tracking.\n"
                               "Enter a Bandai number or use Auto detect."),
                QStringLiteral("Add card"));
    return false;
}

void YuGiOhBandaiCardEditDialog::buildFlagsRow(QHBoxLayout* flagsBox) {
    holo_ = new QCheckBox(QStringLiteral("Holo"), this);
    signed_ = new QCheckBox(QStringLiteral("Signed"), this);
    altered_ = new QCheckBox(QStringLiteral("Altered"), this);
    flagsBox->addWidget(holo_);
    flagsBox->addWidget(signed_);
    flagsBox->addWidget(altered_);
}

void YuGiOhBandaiCardEditDialog::appendExtraRows(QGridLayout* grid) {
    auto* numberHost = new QWidget(this);
    auto* numberRow = new QHBoxLayout(numberHost);
    numberRow->setContentsMargins(0, 0, 0, 0);
    setNo_ = new QLineEdit(numberHost);
    auto* detectNumber = new QPushButton(QStringLiteral("Auto detect"), numberHost);
    next_ = new QPushButton(QStringLiteral("Next"), numberHost);
    next_->hide();
    numberRow->addWidget(setNo_, 1);
    numberRow->addWidget(detectNumber);
    numberRow->addWidget(next_);

    auto* rarityHost = new QWidget(this);
    auto* rarityRow = new QHBoxLayout(rarityHost);
    rarityRow->setContentsMargins(0, 0, 0, 0);
    rarity_ = new QComboBox(rarityHost);
    for (const char* rarity : kRarities) rarity_->addItem(qUtf8(rarity));
    auto* detectName = new QPushButton(QStringLiteral("Auto detect"), rarityHost);
    rarityRow->addWidget(rarity_, 1);
    rarityRow->addWidget(detectName);

    appendRow(grid, QStringLiteral("No."), numberHost);
    appendRow(grid, QStringLiteral("Rarity"), rarityHost);
    connect(setNo_, &QLineEdit::textEdited, this, [this]() { markSetNoLookupEdited(); });
    connect(detectNumber, &QPushButton::clicked, this, [this]() { detect(true); });
    connect(detectName, &QPushButton::clicked, this, [this]() { detect(false); });
    connect(rarity_, &QComboBox::currentTextChanged, this, [this](const QString& text) {
        if (text == QStringLiteral("Holo Seal") && holo_) holo_->setChecked(true);
    });
    connect(next_, &QPushButton::clicked, this, [this]() {
        if (cached_.size() <= 1) return;
        ring_ = (ring_ + 1) % cached_.size();
        const auto& print = cached_[ring_];
        setNo_->setText(qUtf8(print.setNo));
        if (!print.name.empty() && nameControl()) nameControl()->setText(qUtf8(print.name));
        if (!print.rarity.empty()) {
            const int index = rarity_->findText(qUtf8(print.rarity));
            if (index >= 0) rarity_->setCurrentIndex(index);
            else {
                rarity_->addItem(qUtf8(print.rarity));
                rarity_->setCurrentIndex(rarity_->count() - 1);
            }
        }
    });
}

void YuGiOhBandaiCardEditDialog::readExtraFromCard() {
    if (setNo_) setNo_->setText(qUtf8(constCard().setNo));
    if (rarity_ && !constCard().rarity.empty()) {
        int index = rarity_->findText(qUtf8(constCard().rarity));
        if (index < 0) {
            rarity_->addItem(qUtf8(constCard().rarity));
            index = rarity_->count() - 1;
        }
        rarity_->setCurrentIndex(index);
    }
    if (holo_) holo_->setChecked(constCard().holo);
    if (signed_) signed_->setChecked(constCard().signed_);
    if (altered_) altered_->setChecked(constCard().altered);
}

void YuGiOhBandaiCardEditDialog::writeExtraToCard() {
    if (setNo_) {
        mutableCard().setNo = YuGiOhBandaiSetSource::normalizeCardNumber(toUtf8(setNo_->text()));
    }
    if (rarity_) mutableCard().rarity = toUtf8(rarity_->currentText());
    if (holo_) mutableCard().holo = holo_->isChecked();
    if (signed_) mutableCard().signed_ = signed_->isChecked();
    if (altered_) mutableCard().altered = altered_->isChecked();
}

void YuGiOhBandaiCardEditDialog::detect(bool byNumber) {
    syncCardFromControls();
    const auto card = constCard();
    if (card.set.id.empty()) {
        showMessage(this, QStringLiteral("Select a set first."), QStringLiteral("Auto detect"));
        return;
    }
    const std::string name = trimCopy(card.name);
    const std::string setNo = trimCopy(card.setNo);
    if (byNumber && setNo.empty()) {
        showMessage(this, QStringLiteral("Enter a set number."), QStringLiteral("Auto detect"));
        return;
    }
    if (!byNumber && name.empty()) {
        showMessage(this, QStringLiteral("Enter a card name."), QStringLiteral("Auto detect"));
        return;
    }
    auto state = state_;
    CardPreviewService* service = &cardPreview_;
    std::thread([state, service, this, byNumber, name, setNo, setId = card.set.id]() {
        auto detected = byNumber ? service->detectVariantsBySetNo(Game::YuGiOhBandai, setId, setNo)
                                 : service->detectPrintVariants(Game::YuGiOhBandai, name, setId);
        QMetaObject::invokeMethod(
            QApplication::instance(),
            [state, this, detected = std::move(detected)]() mutable {
                if (!state->alive.load()) return;
                applyPrints(std::move(detected), true);
            },
            Qt::QueuedConnection);
    }).detach();
}

void YuGiOhBandaiCardEditDialog::applyPrints(Result<std::vector<AutoDetectedPrint>> detected,
                                             bool showFailure) {
    if (!detected) {
        if (showFailure) {
            showMessage(this, "Auto detect failed: " + detected.error(), QStringLiteral("Auto detect"),
                        QMessageBox::Warning);
        }
        return;
    }
    cached_ = std::move(detected).value();
    ring_ = 0;
    if (cached_.empty()) return;
    const auto& print = cached_.front();
    if (setNo_) setNo_->setText(qUtf8(print.setNo));
    if (!print.name.empty() && nameControl()) nameControl()->setText(qUtf8(print.name));
    if (!print.rarity.empty() && rarity_) {
        int index = rarity_->findText(qUtf8(print.rarity));
        if (index < 0) {
            rarity_->addItem(qUtf8(print.rarity));
            index = rarity_->count() - 1;
        }
        rarity_->setCurrentIndex(index);
        if (print.rarity == "Holo Seal" && holo_) holo_->setChecked(true);
    }
    if (next_) next_->setVisible(cached_.size() > 1);
}

}  // namespace ccm::ui
