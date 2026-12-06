#include "ccm/ui/MainWindow.hpp"

#include "ccm/ui/AppVersion.hpp"
#include "ccm/ui/CardListHost.hpp"
#include "ccm/ui/IGameView.hpp"
#include "ccm/ui/SelectedCardHost.hpp"
#include "ccm/ui/SettingsDialog.hpp"
#include "ccm/ui/SvgIcons.hpp"
#include "ccm/ui/Theme.hpp"
#include "ccm/ui/UiText.hpp"

#include <QDialog>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

#include <filesystem>
#include <fstream>

namespace ccm::ui {
namespace {

constexpr int kToolbarIconPx = 18;

std::string dirNameForGame(Game game) {
    switch (game) {
        case Game::Magic:           return "magic";
        case Game::Pokemon:         return "pokemon";
        case Game::YuGiOh:          return "yugioh";
        case Game::YuGiOhBandai:    return "yugiohbandai";
        case Game::DigiBattle99:    return "digibattle99";
        case Game::JapanesePokemon: return "pokemon";
    }
    return "magic";
}

void ensureDataStorageScaffold(const Configuration& cfg) {
    namespace fs = std::filesystem;
    const fs::path root(cfg.dataStorage);
    std::error_code ec;
    fs::create_directories(root, ec);
    if (ec) return;

    const fs::path dataConfigPath = root / "config.json";
    if (!fs::exists(dataConfigPath, ec)) {
        std::ofstream out(dataConfigPath.string(), std::ios::out | std::ios::trunc);
        if (out.is_open()) {
            out << "{\n"
                << "  \"dataStorage\": \"" << cfg.dataStorage << "\",\n"
                << "  \"defaultGame\": \"" << to_string(cfg.defaultGame) << "\",\n"
                << "  \"theme\": \"" << to_string(cfg.theme) << "\"\n"
                << "}\n";
        }
    }

    for (Game game : allGames()) {
        const fs::path gameRoot = root / dirNameForGame(game);
        fs::create_directories(gameRoot / "images", ec);
        if (ec) continue;
        const fs::path collectionPath = gameRoot / "collection.json";
        if (!fs::exists(collectionPath, ec)) {
            std::ofstream out(collectionPath.string(), std::ios::out | std::ios::trunc);
            if (out.is_open()) out << "{}\n";
        }
    }
}

QToolButton* toolButton(QWidget* parent, const char* svg, const QString& tip) {
    auto* button = new QToolButton(parent);
    button->setAutoRaise(true);
    button->setToolTip(tip);
    button->setIcon(QIcon(svgIconPixmap(svg, kToolbarIconPx, paletteTextHex().toUtf8().constData())));
    button->setIconSize(QSize(kToolbarIconPx, kToolbarIconPx));
    return button;
}

}  // namespace

MainWindow::MainWindow(AppContext& ctx)
    : QMainWindow(nullptr), ctx_(ctx), activeGame_(ctx.config.current().defaultGame) {
    setWindowTitle(QStringLiteral("Card Collection Manager 3"));
    setWindowIcon(QIcon(QStringLiteral(":/app-icon.ico")));
    resize(1331, 770);
    applyTheme(ctx_.config.current().theme);
    buildMenus();
    buildChrome();
    onStatusMessage(QStringLiteral("Ready"));
    onStatusMessage(QStringLiteral("Loading collection..."));
    QTimer::singleShot(0, this, [this]() {
        mountActiveView();
        if (auto* view = activeView()) view->refreshCollection();
        onStatusMessage(QStringLiteral("Ready"));
    });
}

void MainWindow::buildMenus() {
    auto* file = menuBar()->addMenu(QStringLiteral("File"));
    file->addAction(QStringLiteral("Settings..."), QKeySequence(QStringLiteral("Ctrl+,")), this,
                    &MainWindow::onSettings);
    file->addSeparator();
    file->addAction(QStringLiteral("Quit"), QKeySequence(QStringLiteral("Ctrl+Q")), this,
                    &QWidget::close);

    auto* game = menuBar()->addMenu(QStringLiteral("Game"));
    for (auto* view : ctx_.gameViews) {
        if (view == nullptr) continue;
        auto* action = game->addAction(qUtf8(view->displayName()));
        action->setCheckable(true);
        action->setChecked(view->gameId() == activeGame_);
        connect(action, &QAction::triggered, this, [this, action, gameMenu = game, id = view->gameId()]() {
            for (auto* other : gameMenu->actions()) other->setChecked(other == action);
            switchGame(id);
        });
    }

    auto* sets = menuBar()->addMenu(QStringLiteral("Sets"));
    for (auto* view : ctx_.gameViews) {
        if (view == nullptr) continue;
        sets->addAction(qUtf8(view->updateSetsMenuLabel()), this,
                        [this, id = view->gameId()]() { onUpdateSets(id); });
    }

    auto* help = menuBar()->addMenu(QStringLiteral("Help"));
    help->addAction(QStringLiteral("About"), this, &MainWindow::onAbout);
}

void MainWindow::buildChrome() {
    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(6, 6, 6, 6);

    toolbar_ = new QWidget(central);
    auto* bar = new QHBoxLayout(toolbar_);
    bar->setContentsMargins(0, 0, 0, 0);
    auto* add = toolButton(toolbar_, kSvgToolbarAdd, QStringLiteral("Add Card"));
    editButton_ = toolButton(toolbar_, kSvgToolbarEdit, QStringLiteral("Edit"));
    auto* del = toolButton(toolbar_, kSvgToolbarDelete, QStringLiteral("Delete"));
    filter_ = new QLineEdit(toolbar_);
    filter_->setPlaceholderText(QStringLiteral("Filter"));
    filter_->setClearButtonEnabled(true);
    filter_->setMinimumWidth(220);
    bar->addWidget(add);
    bar->addWidget(editButton_);
    bar->addWidget(del);
    bar->addStretch(1);
    bar->addWidget(filter_);
    root->addWidget(toolbar_);

    stack_ = new QStackedWidget(central);
    root->addWidget(stack_, 1);
    setCentralWidget(central);

    status_ = new QLabel(QStringLiteral("Ready"), this);
    statusBar()->addWidget(status_);

    connect(add, &QToolButton::clicked, this, [this]() {
        if (auto* view = activeView()) view->onAddCard(this);
    });
    connect(editButton_, &QToolButton::clicked, this, [this]() {
        if (auto* view = activeView()) view->onEditCard(this);
    });
    connect(del, &QToolButton::clicked, this, [this]() {
        if (auto* view = activeView()) view->onDeleteCard(this);
    });
    connect(filter_, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (auto* view = activeView()) view->setFilter(toUtf8(text));
    });
    filter_->installEventFilter(this);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == filter_ && event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
            if (auto* view = activeView()) view->nudgeSelection(key->key() == Qt::Key_Up ? -1 : 1);
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::applyActiveTheme() {
    applyTheme(ctx_.config.current().theme);
    const QByteArray hex = paletteTextHex().toUtf8();
    const auto buttons = toolbar_->findChildren<QToolButton*>();
    const char* glyphs[] = {kSvgToolbarAdd, kSvgToolbarEdit, kSvgToolbarDelete};
    int index = 0;
    for (auto* button : buttons) {
        if (index >= 3) break;
        button->setIcon(QIcon(svgIconPixmap(glyphs[index], kToolbarIconPx, hex.constData())));
        ++index;
    }
    for (auto* view : ctx_.gameViews) {
        if (view != nullptr) view->applyTheme();
    }
}

void MainWindow::attachSignals(IGameView* view) {
    if (view == nullptr || attached_.count(view) != 0) return;
    attached_.insert(view);
    if (auto* list = view->listHost()) {
        connect(list, &CardListHost::statusMessage, this, &MainWindow::onStatusMessage);
        connect(list, &CardListHost::cardSelectionChanged, this, [this, view]() {
            if (editButton_ == nullptr || view->listHost() == nullptr) return;
            // hostsOwnLayout games hide the shared toolbar; this still tracks multi-select.
            editButton_->setVisible(true);
        });
    }
    if (auto* selected = view->selectedHost()) {
        connect(selected, &SelectedCardHost::previewStatus, this, &MainWindow::onStatusMessage);
    }
}

IGameView* MainWindow::activeView() {
    for (auto* view : ctx_.gameViews) {
        if (view != nullptr && view->gameId() == activeGame_) return view;
    }
    return nullptr;
}

void MainWindow::mountActiveView() {
    auto* view = activeView();
    if (view == nullptr || stack_ == nullptr) return;
    toolbar_->setVisible(!view->hostsOwnLayout());

    if (view->hostsOwnLayout()) {
        auto* page = view->contentPanel(stack_);
        if (page == nullptr) return;
        if (stack_->indexOf(page) < 0) stack_->addWidget(page);
        page->show();
        stack_->setCurrentWidget(page);
        attachSignals(view);
        view->applyTheme();
        return;
    }

    if (sharedSplit_ == nullptr) {
        sharedSplit_ = new QSplitter(Qt::Horizontal);
        sharedSplit_->setChildrenCollapsible(false);
        stack_->addWidget(sharedSplit_);
    }
    auto* list = view->listPanel(sharedSplit_);
    auto* selected = view->selectedPanel(sharedSplit_);
    while (sharedSplit_->count() > 0) {
        auto* child = sharedSplit_->widget(0);
        child->setParent(nullptr);
    }
    sharedSplit_->addWidget(selected);
    sharedSplit_->addWidget(list);
    sharedSplit_->setSizes({360, 800});
    stack_->setCurrentWidget(sharedSplit_);
    attachSignals(view);
    view->applyTheme();
}

void MainWindow::switchGame(Game game) {
    if (game == activeGame_) return;
    activeGame_ = game;
    mountActiveView();
    if (auto* view = activeView()) {
        if (filter_ != nullptr) filter_->clear();
        view->setFilter("");
        view->refreshCollection();
        onStatusMessage(qUtf8(view->displayName()));
    }
}

void MainWindow::onStatusMessage(const QString& message) {
    if (status_ != nullptr) status_->setText(message.isEmpty() ? QStringLiteral("Ready") : message);
}

void MainWindow::onSettings() {
    const Theme beforeTheme = ctx_.config.current().theme;
    const std::string beforeData = ctx_.config.current().dataStorage;
    SettingsDialog dialog(this, ctx_.config);
    if (dialog.exec() != QDialog::Accepted) return;
    if (ctx_.config.current().dataStorage != beforeData) {
        ensureDataStorageScaffold(ctx_.config.current());
        for (auto* view : ctx_.gameViews) {
            if (view != nullptr) view->refreshCollection();
        }
    }
    if (ctx_.config.current().theme != beforeTheme) applyActiveTheme();
}

void MainWindow::onAbout() {
    QMessageBox::about(this, QStringLiteral("About Card Collection Manager 3"),
                       QStringLiteral("Card Collection Manager 3\nVersion: %1\n\n"
                                      "Desktop card collection manager.")
                           .arg(qUtf8(kAppVersion)));
}

void MainWindow::onUpdateSets(Game game) {
    IGameView* target = nullptr;
    for (auto* view : ctx_.gameViews) {
        if (view != nullptr && view->gameId() == game) target = view;
    }
    if (target == nullptr) return;
    onStatusMessage(QStringLiteral("Updating %1 sets...").arg(qUtf8(target->displayName())));
    const std::string status = target->onUpdateSets(this);
    onStatusMessage(qUtf8(status));
}

}  // namespace ccm::ui
