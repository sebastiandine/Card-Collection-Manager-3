#pragma once

#include "ccm/domain/MagicCard.hpp"
#include "ccm/services/MagicDeckCheck.hpp"

#include <QWidget>

#include <vector>

class QListWidget;
class QPlainTextEdit;
class QStackedWidget;

namespace ccm::ui {

class MagicDeckCheckPanel : public QWidget {
    Q_OBJECT

public:
    explicit MagicDeckCheckPanel(QWidget* parent = nullptr);

    void setCollection(std::vector<MagicCard> cards);

private:
    void analyze();
    void rebuild();

    std::vector<MagicCard> collection_;
    MagicDeckCheckResult result_{};
    bool showingResult_{false};
    QStackedWidget* pages_{nullptr};
    QPlainTextEdit* paste_{nullptr};
    QListWidget* results_{nullptr};
};

}  // namespace ccm::ui
