#include "ccm/ui/DigiBattle99CardEditDialog.hpp"

#include "ccm/ui/UiText.hpp"

#include <QApplication>
#include <QTimer>

#include <cctype>
#include <thread>

namespace ccm::ui {
namespace {
std::string trimCopy(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.erase(text.begin());
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
    return text;
}
}  // namespace

DigiBattle99CardEditDialog::DigiBattle99CardEditDialog(
    QWidget* parent, ImageService& imageService, SetService& setService, CardPreviewService& cardPreview,
    EditMode mode, DigiBattle99Card initial, const std::vector<Set>* preloadedSets)
    : BaseCardEditDialog<DigiBattle99Card>(
          parent,
          mode == EditMode::Create ? QStringLiteral("Add Digimon Card")
                                   : QStringLiteral("Edit Digimon Card"),
          imageService, setService, mode, std::move(initial), Game::DigiBattle99, preloadedSets),
      cardPreview_(cardPreview),
      state_(std::make_shared<State>()) {
    buildAndPopulate();
    if (mode == EditMode::Edit) {
        QTimer::singleShot(0, this, [this]() { detect(); });
    }
}

DigiBattle99CardEditDialog::~DigiBattle99CardEditDialog() {
    if (state_) state_->alive.store(false);
}

void DigiBattle99CardEditDialog::onCardLookupContextChanged() { clearCache(); }

void DigiBattle99CardEditDialog::buildFlagsRow(QHBoxLayout* flagsBox) {
    holo_ = new QCheckBox(QStringLiteral("Holo"), this);
    firstEdition_ = new QCheckBox(QStringLiteral("1. Edition"), this);
    signed_ = new QCheckBox(QStringLiteral("Signed"), this);
    altered_ = new QCheckBox(QStringLiteral("Altered"), this);
    flagsBox->addWidget(holo_);
    flagsBox->addWidget(firstEdition_);
    flagsBox->addWidget(signed_);
    flagsBox->addWidget(altered_);
}

void DigiBattle99CardEditDialog::appendExtraRows(QGridLayout* grid) {
    auto* host = new QWidget(this);
    auto* row = new QHBoxLayout(host);
    row->setContentsMargins(0, 0, 0, 0);
    setNo_ = new QLineEdit(host);
    auto* detectButton = new QPushButton(QStringLiteral("Auto detect"), host);
    next_ = new QPushButton(QStringLiteral("Next"), host);
    next_->hide();
    row->addWidget(setNo_, 1);
    row->addWidget(detectButton);
    row->addWidget(next_);
    appendRow(grid, QStringLiteral("Set #"), host);
    connect(setNo_, &QLineEdit::textEdited, this, [this]() { markSetNoLookupEdited(); });
    connect(detectButton, &QPushButton::clicked, this, [this]() { detect(); });
    connect(next_, &QPushButton::clicked, this, [this]() {
        if (cached_.size() <= 1) return;
        ring_ = (ring_ + 1) % cached_.size();
        setNo_->setText(qUtf8(cached_[ring_].setNo));
        if (!cached_[ring_].name.empty() && nameControl()) nameControl()->setText(qUtf8(cached_[ring_].name));
    });
}

void DigiBattle99CardEditDialog::readExtraFromCard() {
    if (setNo_) setNo_->setText(qUtf8(constCard().setNo));
    if (holo_) holo_->setChecked(constCard().holo);
    if (firstEdition_) firstEdition_->setChecked(constCard().firstEdition);
    if (signed_) signed_->setChecked(constCard().signed_);
    if (altered_) altered_->setChecked(constCard().altered);
}

void DigiBattle99CardEditDialog::writeExtraToCard() {
    if (setNo_) mutableCard().setNo = toUtf8(setNo_->text());
    if (holo_) mutableCard().holo = holo_->isChecked();
    if (firstEdition_) mutableCard().firstEdition = firstEdition_->isChecked();
    if (signed_) mutableCard().signed_ = signed_->isChecked();
    if (altered_) mutableCard().altered = altered_->isChecked();
}

void DigiBattle99CardEditDialog::clearCache() {
    ++epoch_;
    cached_.clear();
    ring_ = 0;
    if (next_) next_->hide();
}

void DigiBattle99CardEditDialog::detect() {
    syncCardFromControls();
    const auto card = constCard();
    if (card.set.name.empty() && card.set.id.empty()) {
        showMessage(this, QStringLiteral("Select a set first."), QStringLiteral("Auto detect"));
        return;
    }
    const std::string name = trimCopy(card.name);
    const std::string setNo = trimCopy(card.setNo);
    if (name.empty() && setNo.empty()) {
        showMessage(this, QStringLiteral("Enter a card name or set number."),
                    QStringLiteral("Auto detect"));
        return;
    }
    const unsigned epoch = epoch_;
    const bool byNumber = shouldDetectBySetNo(name.empty(), setNo.empty());
    auto state = state_;
    CardPreviewService* service = &cardPreview_;
    const std::string key = card.set.name.empty() ? card.set.id : card.set.name;
    std::thread([state, service, this, epoch, byNumber, name, setNo, key]() {
        auto detected = byNumber ? service->detectVariantsBySetNo(Game::DigiBattle99, key, setNo)
                                 : service->detectPrintVariants(Game::DigiBattle99, name, key);
        QMetaObject::invokeMethod(
            QApplication::instance(),
            [state, this, epoch, byNumber, detected = std::move(detected)]() mutable {
                if (!state->alive.load()) return;
                applyPrints(std::move(detected), byNumber, true);
                (void)epoch;
            },
            Qt::QueuedConnection);
    }).detach();
}

void DigiBattle99CardEditDialog::applyPrints(Result<std::vector<AutoDetectedPrint>> detected,
                                             bool fillName, bool showFailure) {
    if (!detected) {
        if (showFailure) {
            showMessage(this, "Auto detect failed: " + detected.error(), QStringLiteral("Auto detect"),
                        QMessageBox::Warning);
        }
        return;
    }
    cached_ = std::move(detected).value();
    ring_ = 0;
    if (!cached_.empty()) {
        if (setNo_) setNo_->setText(qUtf8(cached_.front().setNo));
        if (fillName && nameControl() && !cached_.front().name.empty()) {
            nameControl()->setText(qUtf8(cached_.front().name));
        }
    }
    if (next_) next_->setVisible(cached_.size() > 1);
}

}  // namespace ccm::ui
