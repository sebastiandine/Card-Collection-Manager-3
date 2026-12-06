#pragma once

#include "ccm/domain/Enums.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/services/ImageService.hpp"
#include "ccm/ui/ImageViewerDialog.hpp"
#include "ccm/ui/SelectedCardHost.hpp"
#include "ccm/ui/SvgIcons.hpp"
#include "ccm/ui/Theme.hpp"
#include "ccm/ui/UiText.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

namespace ccm::ui {

template <typename TCard>
class BaseSelectedCardPanel : public SelectedCardHost {
public:
    using card_type = TCard;

    void setCard(std::optional<TCard> card) {
        const std::optional<std::uint32_t> newId =
            card ? std::optional<std::uint32_t>{card->id} : std::nullopt;
        const bool fetchTargetChanged = (newId != lastFetchedId_);
        card_ = std::move(card);

        if (!card_) {
            for (auto& row : detailRows_) row.value->setText(qUtf8(row.emptyLabel));
            noteLabel_->setVisible(false);
            noteValue_->setVisible(false);
            for (auto& flag : flagIcons_) flag.icon->setVisible(false);
            flagsLabel_->setVisible(false);
            if (fetchTargetChanged) {
                state_->currentGen.fetch_add(1);
                lastFetchedId_.reset();
                clearPreview();
                previewStatus_->clear();
                emit previewStatus(QString());
            }
        } else {
            const auto& current = *card_;
            for (auto& row : detailRows_) {
                row.value->setText(qUtf8(detailValueFor(current, row.key)));
            }
            const std::string note = detailValueFor(current, kNoteKey);
            const bool hasNote = !note.empty();
            noteValue_->setText(qUtf8(note));
            noteLabel_->setVisible(hasNote);
            noteValue_->setVisible(hasNote);
            bool anyFlag = false;
            for (auto& flag : flagIcons_) {
                const bool on = isFlagSet(current, flag.key);
                flag.icon->setVisible(on);
                if (on) anyFlag = true;
            }
            flagsLabel_->setVisible(anyFlag);
            if (fetchTargetChanged) startPreviewFetch(current);
        }
        rebuildImageList();
    }

    void refreshIconColors() {
        const QByteArray hex = paletteTextHex().toUtf8();
        for (auto& flag : flagIcons_) {
            flag.icon->setPixmap(svgIconPixmap(flag.svg, kFlagIconSize, hex.constData()));
        }
    }

    ~BaseSelectedCardPanel() override {
        if (state_) {
            state_->alive.store(false);
            state_->panel = nullptr;
        }
    }

protected:
    using DetailKey = int;
    static constexpr DetailKey kNoteKey = -1;

    struct DetailRowSpec {
        std::string label;
        DetailKey key;
        std::string emptyLabel;
    };

    struct FlagIconSpec {
        const char* svg;
        const char* tooltip;
        DetailKey key;
    };

    [[nodiscard]] virtual std::vector<DetailRowSpec> declareDetailRows() const = 0;
    [[nodiscard]] virtual std::vector<FlagIconSpec> declareFlagIcons() const = 0;
    [[nodiscard]] virtual std::string detailValueFor(const TCard& card, DetailKey key) const = 0;
    [[nodiscard]] virtual bool isFlagSet(const TCard& card, DetailKey key) const = 0;
    [[nodiscard]] virtual std::tuple<std::string, std::string, std::string>
        previewKey(const TCard& card) const = 0;
    [[nodiscard]] virtual Game gameId() const noexcept = 0;
    [[nodiscard]] virtual Game previewGameFor(const TCard& /*card*/) const noexcept {
        return gameId();
    }

    BaseSelectedCardPanel(QWidget* parent, ImageService& imageService,
                          CardPreviewService& cardPreview)
        : SelectedCardHost(parent),
          imageService_(imageService),
          cardPreview_(cardPreview),
          state_(std::make_shared<PreviewState>()) {
        exeDirForBundledAssets_ =
            std::filesystem::path(QCoreApplication::applicationFilePath().toStdWString())
                .parent_path()
                .string();
        state_->panel = this;
    }

    void buildLayout() {
        auto* root = new QVBoxLayout(this);
        previewLabel_ = new QLabel(this);
        previewLabel_->setAlignment(Qt::AlignCenter);
        previewLabel_->setMinimumSize(kPreviewWidth, kPreviewHeight);
        previewStatus_ = new QLabel(this);
        previewStatus_->setAlignment(Qt::AlignCenter);
        root->addWidget(previewLabel_);
        root->addWidget(previewStatus_);

        auto* form = new QFormLayout();
        for (const auto& spec : declareDetailRows()) {
            auto* label = new QLabel(qUtf8(spec.label), this);
            auto* value = new QLabel(this);
            value->setWordWrap(true);
            value->setTextInteractionFlags(Qt::TextSelectableByMouse);
            QFont font = label->font();
            font.setBold(true);
            label->setFont(font);
            form->addRow(label, value);
            detailRows_.push_back(DetailRow{label, value, spec.key, spec.emptyLabel});
        }

        flagsLabel_ = new QLabel(this);
        auto* flagRow = new QWidget(this);
        auto* flagLayout = new QHBoxLayout(flagRow);
        flagLayout->setContentsMargins(0, 0, 0, 0);
        const QByteArray hex = paletteTextHex().toUtf8();
        for (const auto& spec : declareFlagIcons()) {
            auto* icon = new QLabel(flagRow);
            icon->setPixmap(svgIconPixmap(spec.svg, kFlagIconSize, hex.constData()));
            icon->setToolTip(qUtf8(spec.tooltip));
            flagLayout->addWidget(icon);
            flagIcons_.push_back(FlagIcon{icon, spec.svg, spec.key});
        }
        flagLayout->addStretch(1);
        form->addRow(flagsLabel_, flagRow);

        noteLabel_ = new QLabel(QStringLiteral("Note"), this);
        noteValue_ = new QLabel(this);
        noteValue_->setWordWrap(true);
        QFont noteFont = noteLabel_->font();
        noteFont.setBold(true);
        noteLabel_->setFont(noteFont);
        form->addRow(noteLabel_, noteValue_);

        imageList_ = new QListWidget(this);
        imageList_->setMaximumHeight(96);
        auto* imagesLabel = new QLabel(QStringLiteral("Images"), this);
        QFont imagesFont = imagesLabel->font();
        imagesFont.setBold(true);
        imagesLabel->setFont(imagesFont);
        form->addRow(imagesLabel, imageList_);
        root->addLayout(form);
        connect(imageList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) {
            openImageViewer();
        });
        setCard(std::nullopt);
    }

private:
    struct PreviewState {
        std::atomic<bool> alive{true};
        std::atomic<unsigned> currentGen{0};
        BaseSelectedCardPanel* panel{nullptr};
    };

    struct DetailRow {
        QLabel* label;
        QLabel* value;
        DetailKey key;
        std::string emptyLabel;
    };

    struct FlagIcon {
        QLabel* icon;
        const char* svg;
        DetailKey key;
    };

    static constexpr int kPreviewWidth = 250;
    static constexpr int kPreviewHeight = 350;
    static constexpr int kFlagIconSize = 14;

    static std::string fallbackImageUrlForGame(Game game) {
        switch (game) {
            case Game::Magic:
                return "https://gamepedia.cursecdn.com/mtgsalvation_gamepedia/f/f8/Magic_card_back.jpg";
            case Game::Pokemon:
                return "https://archives.bulbagarden.net/media/upload/1/17/Cardback.jpg";
            case Game::JapanesePokemon:
                return "https://archives.bulbagarden.net/media/upload/2/2a/TCG_Card_Back_Japanese.jpg";
            case Game::YuGiOh:
                return "https://ms.yugipedia.com/thumb/e/e5/Back-EN.png/250px-Back-EN.png";
            case Game::DigiBattle99:
                return {};
            case Game::YuGiOhBandai:
                return "https://ms.yugipedia.com//3/34/Back-BAN-JP-1999.png";
        }
        return {};
    }

    void clearPreview() { previewLabel_->clear(); }

    void startPreviewFetch(const TCard& card) {
        clearPreview();
        previewStatus_->setText(QStringLiteral("Loading preview..."));
        emit previewStatus(QString());
        lastFetchedId_ = card.id;

        const unsigned gen = state_->currentGen.fetch_add(1) + 1;
        auto state = state_;
        CardPreviewService* service = &cardPreview_;
        auto [name, setId, setNo] = previewKey(card);
        const Game game = previewGameFor(card);
        const std::string exeDir = exeDirForBundledAssets_;

        std::thread([state, gen, service, name = std::move(name), setId = std::move(setId),
                     setNo = std::move(setNo), game, exeDir]() mutable {
            auto bytes = service->fetchPreviewBytes(game, name, setId, setNo);
            bool ok = bytes.isOk();
            bool usedFallback = false;
            std::string payload = ok ? std::move(bytes).value() : std::string{};
            std::string err = ok ? std::string{} : bytes.error();

            auto applyFallback = [&](std::string next) {
                if (next.empty()) return;
                payload = std::move(next);
                ok = true;
                usedFallback = true;
                err.clear();
            };

            if (!ok || payload.empty()) {
                if (game == Game::YuGiOh) {
                    if (auto fb = service->fetchImageBytesByUrl(
                            "https://ms.yugipedia.com/thumb/e/e5/Back-EN.png/250px-Back-EN.png");
                        fb.isOk()) {
                        applyFallback(std::move(fb).value());
                    }
                    if (!ok || payload.empty()) {
                        if (auto fb = service->fetchImageBytesByUrl(
                                "https://ms.yugipedia.com/e/e5/Back-EN.png");
                            fb.isOk()) {
                            applyFallback(std::move(fb).value());
                        }
                    }
                    if (!ok || payload.empty()) {
                        const auto asset =
                            std::filesystem::path(exeDir) / "assets" / "ygo_card_back.png";
                        std::ifstream in(asset, std::ios::binary);
                        if (in) {
                            std::ostringstream buffer;
                            buffer << in.rdbuf();
                            applyFallback(buffer.str());
                        }
                    }
                } else if (game == Game::DigiBattle99) {
                    const auto asset =
                        std::filesystem::path(exeDir) / "assets" / "digibattle99_card_back.png";
                    std::ifstream in(asset, std::ios::binary);
                    if (in) {
                        std::ostringstream buffer;
                        buffer << in.rdbuf();
                        applyFallback(buffer.str());
                    }
                } else {
                    const std::string fallbackUrl = fallbackImageUrlForGame(game);
                    if (!fallbackUrl.empty()) {
                        if (auto fallback = service->fetchImageBytesByUrl(fallbackUrl);
                            fallback.isOk()) {
                            applyFallback(std::move(fallback).value());
                        }
                    }
                }
            }

            QMetaObject::invokeMethod(
                QApplication::instance(),
                [state, gen, ok, usedFallback, payload = std::move(payload),
                 err = std::move(err)]() mutable {
                    if (!state->alive.load() || state->panel == nullptr) return;
                    if (state->currentGen.load() != gen) return;
                    state->panel->onPreviewBytes(gen, ok, usedFallback, std::move(payload),
                                                 std::move(err));
                },
                Qt::QueuedConnection);
        }).detach();
    }

    void onPreviewBytes(unsigned gen, bool ok, bool usedFallback, std::string bytes,
                        std::string err) {
        if (gen != state_->currentGen.load()) return;
        if (!ok || bytes.empty()) {
            previewStatus_->setText(QStringLiteral("(no preview available)"));
            clearPreview();
            emit previewStatus(QStringLiteral("Preview unavailable: ") +
                               (err.empty() ? QStringLiteral("no preview returned") : qUtf8(err)));
            return;
        }
        QPixmap pixmap;
        if (!pixmap.loadFromData(reinterpret_cast<const uchar*>(bytes.data()),
                                 static_cast<uint>(bytes.size()))) {
            previewStatus_->setText(QStringLiteral("(preview decode failed)"));
            clearPreview();
            emit previewStatus(QStringLiteral("Preview unavailable: image decode failed"));
            return;
        }
        previewLabel_->setPixmap(
            pixmap.scaled(kPreviewWidth, kPreviewHeight, Qt::KeepAspectRatio,
                          Qt::SmoothTransformation));
        if (usedFallback) {
            previewStatus_->setText(QStringLiteral("(image preview unavailable)"));
            emit previewStatus(
                QStringLiteral("Preview unavailable: showing fallback card-back image."));
        } else {
            previewStatus_->clear();
            emit previewStatus(QString());
        }
    }

    void rebuildImageList() {
        imageList_->clear();
        if (!card_) return;
        for (std::size_t i = 0; i < card_->images.size(); ++i) {
            imageList_->addItem(QStringLiteral("Image %1").arg(i + 1));
        }
    }

    void openImageViewer() {
        if (!card_) return;
        const int sel = imageList_->currentRow();
        if (sel < 0 || static_cast<std::size_t>(sel) >= card_->images.size()) return;
        std::vector<std::filesystem::path> paths;
        paths.reserve(card_->images.size());
        for (const auto& name : card_->images) {
            paths.push_back(imageService_.resolveImagePath(gameId(), name));
        }
        ImageViewerDialog dialog(this, std::move(paths), static_cast<std::size_t>(sel));
        dialog.exec();
    }

    ImageService& imageService_;
    CardPreviewService& cardPreview_;
    std::string exeDirForBundledAssets_;
    std::optional<TCard> card_;
    QLabel* previewLabel_{nullptr};
    QLabel* previewStatus_{nullptr};
    std::vector<DetailRow> detailRows_;
    QLabel* flagsLabel_{nullptr};
    std::vector<FlagIcon> flagIcons_;
    QLabel* noteLabel_{nullptr};
    QLabel* noteValue_{nullptr};
    QListWidget* imageList_{nullptr};
    std::shared_ptr<PreviewState> state_;
    std::optional<std::uint32_t> lastFetchedId_;
};

}  // namespace ccm::ui
