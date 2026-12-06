#include "ccm/ui/SettingsDialog.hpp"

#include "ccm/domain/Enums.hpp"
#include "ccm/ui/UiText.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace ccm::ui {

SettingsDialog::SettingsDialog(QWidget* parent, ConfigService& config)
    : QDialog(parent), config_(config) {
    setWindowTitle(QStringLiteral("Settings"));
    resize(560, 180);
    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();

    auto* dirRow = new QHBoxLayout();
    dataDir_ = new QLineEdit(qUtf8(config_.current().dataStorage), this);
    auto* browse = new QPushButton(QStringLiteral("Browse..."), this);
    dirRow->addWidget(dataDir_, 1);
    dirRow->addWidget(browse);
    form->addRow(QStringLiteral("Data directory:"), dirRow);

    defaultGame_ = new QComboBox(this);
    int selected = 0;
    int index = 0;
    for (const Game game : allGames()) {
        defaultGame_->addItem(displayLabelForGame(game));
        if (game == config_.current().defaultGame) selected = index;
        ++index;
    }
    defaultGame_->setCurrentIndex(selected);
    form->addRow(QStringLiteral("Default game:"), defaultGame_);

    theme_ = new QComboBox(this);
    theme_->addItem(QStringLiteral("Light"));
    theme_->addItem(QStringLiteral("Dark"));
    theme_->setCurrentIndex(config_.current().theme == Theme::Dark ? 1 : 0);
    form->addRow(QStringLiteral("Theme:"), theme_);
    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    root->addWidget(buttons);
    connect(browse, &QPushButton::clicked, this, [this]() {
        const QString chosen = QFileDialog::getExistingDirectory(
            this, QStringLiteral("Choose data directory"), dataDir_->text());
        if (!chosen.isEmpty()) dataDir_->setText(chosen);
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        Configuration next = config_.current();
        next.dataStorage = toUtf8(dataDir_->text());
        const int gameSel = defaultGame_->currentIndex();
        const auto& games = allGames();
        if (gameSel >= 0 && static_cast<std::size_t>(gameSel) < games.size()) {
            next.defaultGame = games[static_cast<std::size_t>(gameSel)];
        }
        next.theme = theme_->currentIndex() == 1 ? Theme::Dark : Theme::Light;
        auto stored = config_.store(std::move(next));
        if (!stored) {
            showMessage(this, "Failed to save settings: " + stored.error(),
                        QStringLiteral("Error"), QMessageBox::Critical);
            return;
        }
        accept();
    });
}

}  // namespace ccm::ui
