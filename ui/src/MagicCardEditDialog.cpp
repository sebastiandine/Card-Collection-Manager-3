#include "ccm/ui/MagicCardEditDialog.hpp"

namespace ccm::ui {

MagicCardEditDialog::MagicCardEditDialog(QWidget* parent, ImageService& imageService,
                                         SetService& setService, EditMode mode, MagicCard initial,
                                         const std::vector<Set>* preloadedSets)
    : BaseCardEditDialog<MagicCard>(parent,
                                    mode == EditMode::Create ? QStringLiteral("Add Magic Card")
                                                             : QStringLiteral("Edit Magic Card"),
                                    imageService, setService, mode, std::move(initial), Game::Magic,
                                    preloadedSets) {
    buildAndPopulate();
}

void MagicCardEditDialog::buildFlagsRow(QHBoxLayout* flagsBox) {
    foil_ = new QCheckBox(QStringLiteral("Foil"), this);
    signed_ = new QCheckBox(QStringLiteral("Signed"), this);
    altered_ = new QCheckBox(QStringLiteral("Altered"), this);
    flagsBox->addWidget(foil_);
    flagsBox->addWidget(signed_);
    flagsBox->addWidget(altered_);
}

void MagicCardEditDialog::readExtraFromCard() {
    if (foil_) foil_->setChecked(constCard().foil);
    if (signed_) signed_->setChecked(constCard().signed_);
    if (altered_) altered_->setChecked(constCard().altered);
}

void MagicCardEditDialog::writeExtraToCard() {
    if (foil_) mutableCard().foil = foil_->isChecked();
    if (signed_) mutableCard().signed_ = signed_->isChecked();
    if (altered_) mutableCard().altered = altered_->isChecked();
}

}  // namespace ccm::ui
