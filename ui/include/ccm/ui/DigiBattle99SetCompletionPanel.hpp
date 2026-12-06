#pragma once

#include "ccm/domain/DigiBattle99Card.hpp"
#include "ccm/domain/DigiBattle99SetCatalog.hpp"
#include "ccm/services/DigiBattle99SetCatalogService.hpp"
#include "ccm/services/DigiBattle99SetCompletion.hpp"

#include <QWidget>

#include <vector>

namespace ccm::ui {

class SetProgressView;

class DigiBattle99SetCompletionPanel : public QWidget {
    Q_OBJECT

public:
    DigiBattle99SetCompletionPanel(QWidget* parent, DigiBattle99SetCatalogService& catalogStore);
    void setCollection(std::vector<DigiBattle99Card> cards);
    void reloadFromStore();

private:
    void rebuild();

    DigiBattle99SetCatalogService& catalogStore_;
    DigiBattle99SetCatalog catalog_{};
    bool loaded_{false};
    std::vector<DigiBattle99Card> collection_;
    std::vector<DigiBattle99SetCompletionProgress> rows_;
    std::vector<Language> languages_;
    SetProgressView* view_{nullptr};
};

}  // namespace ccm::ui
