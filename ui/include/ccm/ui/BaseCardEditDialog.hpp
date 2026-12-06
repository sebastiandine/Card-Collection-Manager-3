#pragma once

#include "ccm/domain/Enums.hpp"
#include "ccm/domain/Set.hpp"
#include "ccm/services/ImageService.hpp"
#include "ccm/services/SetService.hpp"
#include "ccm/ui/ImageViewerDialog.hpp"
#include "ccm/ui/UiText.hpp"
#include "ccm/util/CardLookupDetect.hpp"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ccm::ui {

enum class EditMode { Create, Edit };

template <typename TCard>
class BaseCardEditDialog : public QDialog {
public:
    using card_type = TCard;

    [[nodiscard]] const TCard& card() const noexcept { return card_; }

protected:
    BaseCardEditDialog(QWidget* parent, const QString& title, ImageService& imageService,
                       SetService& setService, EditMode mode, TCard initial, Game game,
                       const std::vector<Set>* preloadedSets = nullptr)
        : QDialog(parent),
          imageService_(imageService),
          setService_(setService),
          mode_(mode),
          card_(std::move(initial)),
          game_(game),
          preloadedSets_(preloadedSets) {
        setWindowTitle(title);
        resize(560, 540);
    }

    void buildAndPopulate() {
        if (preloadedSets_ == nullptr) readSets();
        buildLayout();
        populateChoices();
        openingSnapshot_ = card_;
    }

    virtual void buildFlagsRow(QHBoxLayout* flagsBox) = 0;
    virtual void appendPreSetRows(QGridLayout* /*grid*/) {}
    virtual void appendExtraRows(QGridLayout* /*grid*/) {}
    virtual void readExtraFromCard() {}
    virtual void writeExtraToCard() {}

    [[nodiscard]] virtual std::span<const Language> languagesForChoice() const {
        return allLanguages();
    }

    [[nodiscard]] virtual std::string updateMenuName() const { return "Update Sets"; }

    [[nodiscard]] virtual std::string emptySetMessage() const {
        return "(no sets cached - use Sets > " + updateMenuName() + ")";
    }

    virtual void onCardLookupContextChanged() {}

    void markNameLookupEdited() { lastLookupEditField_ = CardLookupEditField::Name; }

    void markSetNoLookupEdited() {
        lastLookupEditField_ = CardLookupEditField::SetNo;
        onCardLookupContextChanged();
    }

    [[nodiscard]] CardLookupEditField lastLookupEditField() const noexcept {
        return lastLookupEditField_;
    }

    [[nodiscard]] bool shouldDetectBySetNo(bool nameEmpty, bool setNoEmpty) const noexcept {
        return preferDetectBySetNo(nameEmpty, setNoEmpty, lastLookupEditField_);
    }

    [[nodiscard]] virtual bool validateExtraFields() { return true; }

    void appendRow(QGridLayout* grid, const QString& label, QWidget* ctrl) {
        const int row = grid->rowCount();
        grid->addWidget(new QLabel(label, this), row, 0, Qt::AlignVCenter);
        grid->addWidget(ctrl, row, 1);
    }

    [[nodiscard]] TCard& mutableCard() noexcept { return card_; }
    [[nodiscard]] const TCard& constCard() const noexcept { return card_; }
    void syncCardFromControls() { writeFromControls(); }
    [[nodiscard]] QComboBox* setComboControl() const noexcept { return setCombo_; }
    [[nodiscard]] QLineEdit* nameControl() const noexcept { return nameCtrl_; }
    [[nodiscard]] QComboBox* languageChoiceControl() const noexcept { return languageChoice_; }

    [[nodiscard]] const Set* selectedSetFromControls() const {
        const auto& available = availableSets();
        if (setCombo_ == nullptr || !setCombo_->isEnabled()) return nullptr;
        const int sel = setCombo_->currentIndex();
        if (sel < 0 || static_cast<std::size_t>(sel) >= available.size()) return nullptr;
        return &available[static_cast<std::size_t>(sel)];
    }

    [[nodiscard]] const std::vector<Set>& availableSets() const noexcept {
        return preloadedSets_ != nullptr ? *preloadedSets_ : sets_;
    }

    void setPreloadedSetsPointer(const std::vector<Set>* sets) noexcept { preloadedSets_ = sets; }

    void refreshSetAndLanguageChoices() { populateChoices(); }

    virtual void customizeSetPickerRow(QHBoxLayout& row, QComboBox* combo) { row.addWidget(combo, 1); }

    virtual void onSetSelectionApplied() {}

    void applySetSelectionByIndex(std::size_t index) {
        const auto& available = availableSets();
        if (setCombo_ == nullptr || !setCombo_->isEnabled()) return;
        if (index >= available.size()) return;
        setCombo_->setCurrentIndex(static_cast<int>(index));
        card_.set = available[index];
        onSetSelectionApplied();
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == setCombo_ && event->type() == QEvent::KeyPress) {
            if (handleSetTypeahead(static_cast<QKeyEvent*>(event))) return true;
        }
        if (watched == setCombo_ && event->type() == QEvent::FocusOut) {
            setTypeaheadPrefix_.clear();
        }
        return QDialog::eventFilter(watched, event);
    }

private:
    void readSets() {
        auto loaded = setService_.getSets(game_);
        if (loaded.isOk()) {
            sets_ = std::move(loaded).value();
            std::sort(sets_.begin(), sets_.end(),
                      [](const Set& a, const Set& b) { return a.releaseDate < b.releaseDate; });
        }
    }

    void buildLayout() {
        auto* root = new QVBoxLayout(this);
        auto* grid = new QGridLayout();
        grid->setColumnStretch(1, 1);

        nameCtrl_ = new QLineEdit(qUtf8(card_.name), this);
        connect(nameCtrl_, &QLineEdit::textEdited, this, [this]() {
            markNameLookupEdited();
            onCardLookupContextChanged();
        });
        appendRow(grid, QStringLiteral("Name"), nameCtrl_);
        appendPreSetRows(grid);

        auto* setHost = new QWidget(this);
        auto* setRow = new QHBoxLayout(setHost);
        setRow->setContentsMargins(0, 0, 0, 0);
        setCombo_ = new QComboBox(setHost);
        customizeSetPickerRow(*setRow, setCombo_);
        appendRow(grid, QStringLiteral("Set"), setHost);
        appendExtraRows(grid);

        amountCtrl_ = new QSpinBox(this);
        amountCtrl_->setRange(1, 255);
        amountCtrl_->setValue(card_.amount);
        appendRow(grid, QStringLiteral("Amount"), amountCtrl_);

        languageChoice_ = new QComboBox(this);
        appendRow(grid, QStringLiteral("Language"), languageChoice_);
        conditionChoice_ = new QComboBox(this);
        appendRow(grid, QStringLiteral("Condition"), conditionChoice_);

        noteCtrl_ = new QPlainTextEdit(qUtf8(card_.note), this);
        noteCtrl_->setFixedHeight(72);
        appendRow(grid, QStringLiteral("Note"), noteCtrl_);

        auto* flagsHost = new QWidget(this);
        auto* flagsBox = new QHBoxLayout(flagsHost);
        flagsBox->setContentsMargins(0, 0, 0, 0);
        buildFlagsRow(flagsBox);
        flagsBox->addStretch(1);
        appendRow(grid, QStringLiteral("Flags"), flagsHost);
        root->addLayout(grid);

        auto* imagesLabel = new QLabel(QStringLiteral("Images"), this);
        imagesList_ = new QListWidget(this);
        for (const auto& name : card_.images) imagesList_->addItem(qUtf8(name));
        auto* addButton = new QPushButton(QStringLiteral("Add image..."), this);
        auto* removeButton = new QPushButton(QStringLiteral("Remove image"), this);
        auto* imageButtons = new QHBoxLayout();
        imageButtons->addWidget(addButton);
        imageButtons->addWidget(removeButton);
        imageButtons->addStretch(1);
        root->addWidget(imagesLabel);
        root->addWidget(imagesList_, 1);
        root->addLayout(imageButtons);

        connect(addButton, &QPushButton::clicked, this, [this]() { onAddImage(); });
        connect(removeButton, &QPushButton::clicked, this, [this]() { onRemoveImage(); });
        connect(imagesList_, &QListWidget::itemDoubleClicked, this,
                [this](QListWidgetItem*) { onImageActivated(); });

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        root->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, this, [this]() { tryAccept(); });

        setCombo_->installEventFilter(this);
        readExtraFromCard();
        QTimer::singleShot(0, this, [this]() {
            if (nameCtrl_ != nullptr) nameCtrl_->setFocus();
        });
    }

    void populateChoices() {
        const auto& available = availableSets();
        setTypeaheadPrefix_.clear();
        setCombo_->clear();
        auto lowerAscii = [](std::string text) {
            std::transform(text.begin(), text.end(), text.begin(),
                           [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            return text;
        };
        const std::string selectedSetId = lowerAscii(card_.set.id);
        int selectIdx = -1;
        for (std::size_t i = 0; i < available.size(); ++i) {
            setCombo_->addItem(qUtf8(available[i].name));
            if (!selectedSetId.empty() && lowerAscii(available[i].id) == selectedSetId) {
                selectIdx = static_cast<int>(i);
            }
        }
        if (available.empty()) {
            setCombo_->addItem(qUtf8(emptySetMessage()));
            setCombo_->setCurrentIndex(0);
            setCombo_->setEnabled(false);
        } else {
            setCombo_->setEnabled(true);
            if (selectIdx < 0) selectIdx = 0;
            setCombo_->setCurrentIndex(selectIdx);
        }

        languageChoice_->clear();
        int langIdx = 0;
        int i = 0;
        for (auto language : languagesForChoice()) {
            languageChoice_->addItem(qUtf8(to_string(language)));
            if (language == card_.language) langIdx = i;
            ++i;
        }
        if (languageChoice_->count() > 0) languageChoice_->setCurrentIndex(langIdx);

        conditionChoice_->clear();
        int condIdx = 0;
        i = 0;
        for (auto condition : allConditions()) {
            conditionChoice_->addItem(qUtf8(to_string(condition)));
            if (condition == card_.condition) condIdx = i;
            ++i;
        }
        if (conditionChoice_->count() > 0) conditionChoice_->setCurrentIndex(condIdx);
    }

    void writeFromControls() {
        const auto& available = availableSets();
        card_.name = toUtf8(nameCtrl_->text());
        card_.amount = static_cast<std::uint8_t>(amountCtrl_->value());
        card_.note = toUtf8(noteCtrl_->toPlainText());
        if (!available.empty() && setCombo_->isEnabled()) {
            const int sel = setCombo_->currentIndex();
            if (sel >= 0 && static_cast<std::size_t>(sel) < available.size()) {
                card_.set = available[static_cast<std::size_t>(sel)];
            }
        }
        if (auto language = languageFromString(toUtf8(languageChoice_->currentText()))) {
            card_.language = *language;
        }
        if (auto condition = conditionFromString(toUtf8(conditionChoice_->currentText()))) {
            card_.condition = *condition;
        }
        writeExtraToCard();
    }

    void onAddImage() {
        const QStringList paths = QFileDialog::getOpenFileNames(
            this, QStringLiteral("Choose image(s)"), QString(),
            QStringLiteral("Image files (*.png *.jpg *.jpeg)"));
        if (paths.isEmpty()) return;
        writeFromControls();
        if (card_.name.empty() || card_.set.id.empty()) {
            showMessage(this, QStringLiteral("Set the card name and set before adding images."),
                        QStringLiteral("Add image"));
            return;
        }
        std::vector<std::string> failed;
        for (const QString& path : paths) {
            const std::string setNameForImage =
                (game_ == Game::YuGiOh && !card_.set.id.empty()) ? card_.set.id : card_.set.name;
            auto added = imageService_.addImage(
                game_, std::filesystem::path(path.toStdWString()), mode_ == EditMode::Create,
                card_.id, setNameForImage, card_.name, card_.images);
            if (!added) {
                failed.push_back(toUtf8(path) + " (" + added.error() + ")");
                continue;
            }
            card_.images.push_back(added.value());
            imagesList_->addItem(qUtf8(added.value()));
        }
        if (!failed.empty()) {
            std::string message = "Some images could not be added:\n\n";
            for (const auto& err : failed) message += "- " + err + '\n';
            showMessage(this, message, QStringLiteral("Add image"), QMessageBox::Warning);
        }
    }

    void onRemoveImage() {
        const int sel = imagesList_->currentRow();
        if (sel < 0) return;
        const std::string name = toUtf8(imagesList_->item(sel)->text());
        auto removed = imageService_.removeImage(game_, name);
        if (!removed) {
            showMessage(this, "Failed to remove image: " + removed.error(), QStringLiteral("Error"),
                        QMessageBox::Critical);
            return;
        }
        card_.images.erase(card_.images.begin() + sel);
        delete imagesList_->takeItem(sel);
    }

    void onImageActivated() {
        const int sel = imagesList_->currentRow();
        if (sel < 0 || static_cast<std::size_t>(sel) >= card_.images.size()) return;
        std::vector<std::filesystem::path> paths;
        paths.reserve(card_.images.size());
        for (const auto& name : card_.images) {
            paths.push_back(imageService_.resolveImagePath(game_, name));
        }
        ImageViewerDialog dialog(this, std::move(paths), static_cast<std::size_t>(sel));
        dialog.exec();
    }

    void tryAccept() {
        writeFromControls();
        if (card_.name.empty()) {
            showMessage(this, QStringLiteral("Name is required."), QStringLiteral("Add card"));
            return;
        }
        if (card_.set.id.empty()) {
            showMessage(this,
                        "Pick a set first (use Sets > " + updateMenuName() +
                            " if the list is empty).",
                        QStringLiteral("Add card"));
            return;
        }
        if (!validateExtraFields()) return;
        if (mode_ == EditMode::Edit && !(card_ == openingSnapshot_)) {
            if (!confirmYesNo(this, QStringLiteral("Save changes to this card?"),
                              QStringLiteral("Save changes"))) {
                return;
            }
        }
        accept();
    }

    [[nodiscard]] static QString foldAscii(QString text) {
        text = text.toLower();
        text.replace(QStringLiteral("é"), QStringLiteral("e"));
        text.replace(QStringLiteral("è"), QStringLiteral("e"));
        text.replace(QStringLiteral("ê"), QStringLiteral("e"));
        text.replace(QStringLiteral("à"), QStringLiteral("a"));
        text.replace(QStringLiteral("á"), QStringLiteral("a"));
        text.replace(QStringLiteral("ñ"), QStringLiteral("n"));
        text.replace(QStringLiteral("ü"), QStringLiteral("u"));
        text.replace(QStringLiteral("ö"), QStringLiteral("o"));
        return text;
    }

    void applySetTypeaheadSelection() {
        const auto& available = availableSets();
        if (setCombo_ == nullptr || available.empty() || setTypeaheadPrefix_.isEmpty()) return;
        const QString prefix = foldAscii(setTypeaheadPrefix_);
        for (std::size_t i = 0; i < available.size(); ++i) {
            if (foldAscii(qUtf8(available[i].name)).startsWith(prefix)) {
                setCombo_->setCurrentIndex(static_cast<int>(i));
                return;
            }
        }
        for (std::size_t i = 0; i < available.size(); ++i) {
            if (foldAscii(qUtf8(available[i].name)).contains(prefix)) {
                setCombo_->setCurrentIndex(static_cast<int>(i));
                return;
            }
        }
    }

    bool handleSetTypeahead(QKeyEvent* event) {
        if (setCombo_ == nullptr || !setCombo_->isEnabled() || availableSets().empty()) return false;
        if (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
            return false;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!setTypeaheadPrefix_.isEmpty() && now - setTypeaheadLastKey_ > kSetTypeaheadReset) {
            setTypeaheadPrefix_.clear();
        }
        setTypeaheadLastKey_ = now;
        if (event->key() == Qt::Key_Backspace) {
            if (!setTypeaheadPrefix_.isEmpty()) setTypeaheadPrefix_.chop(1);
            applySetTypeaheadSelection();
            return true;
        }
        switch (event->key()) {
            case Qt::Key_Tab:
            case Qt::Key_Return:
            case Qt::Key_Enter:
            case Qt::Key_Escape:
            case Qt::Key_Up:
            case Qt::Key_Down:
            case Qt::Key_Left:
            case Qt::Key_Right:
            case Qt::Key_Home:
            case Qt::Key_End:
            case Qt::Key_PageUp:
            case Qt::Key_PageDown:
                return false;
            default:
                break;
        }
        const QString text = event->text();
        if (text.isEmpty() || !text[0].isPrint()) return false;
        setTypeaheadPrefix_ += text.toLower();
        applySetTypeaheadSelection();
        return true;
    }

    ImageService& imageService_;
    SetService& setService_;
    EditMode mode_;
    TCard card_;
    TCard openingSnapshot_{};
    Game game_;
    std::vector<Set> sets_;
    const std::vector<Set>* preloadedSets_{nullptr};
    QLineEdit* nameCtrl_{nullptr};
    CardLookupEditField lastLookupEditField_{CardLookupEditField::None};
    QComboBox* setCombo_{nullptr};
    QSpinBox* amountCtrl_{nullptr};
    QComboBox* languageChoice_{nullptr};
    QComboBox* conditionChoice_{nullptr};
    QPlainTextEdit* noteCtrl_{nullptr};
    QListWidget* imagesList_{nullptr};
    QString setTypeaheadPrefix_;
    std::chrono::steady_clock::time_point setTypeaheadLastKey_{};
    static constexpr std::chrono::milliseconds kSetTypeaheadReset{1000};
};

}  // namespace ccm::ui
