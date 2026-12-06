#pragma once

#include "ccm/domain/Enums.hpp"
#include "ccm/ui/AppContext.hpp"

#include <QMainWindow>

#include <unordered_set>

class QLabel;
class QLineEdit;
class QSplitter;
class QStackedWidget;
class QToolButton;

namespace ccm::ui {

class IGameView;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(AppContext& ctx);

private:
    void buildMenus();
    void buildChrome();
    void applyActiveTheme();
    void mountActiveView();
    void switchGame(Game game);
    void attachSignals(IGameView* view);
    void onStatusMessage(const QString& message);
    void onSettings();
    void onAbout();
    void onUpdateSets(Game game);
    bool eventFilter(QObject* watched, QEvent* event) override;

    [[nodiscard]] IGameView* activeView();

    AppContext& ctx_;
    Game activeGame_{Game::Magic};
    QStackedWidget* stack_{nullptr};
    QWidget* toolbar_{nullptr};
    QLineEdit* filter_{nullptr};
    QLabel* status_{nullptr};
    QToolButton* editButton_{nullptr};
    QSplitter* sharedSplit_{nullptr};
    std::unordered_set<IGameView*> attached_;
};

}  // namespace ccm::ui
