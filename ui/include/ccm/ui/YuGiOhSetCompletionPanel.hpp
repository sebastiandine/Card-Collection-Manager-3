#pragma once

#include "ccm/domain/YuGiOhCard.hpp"
#include "ccm/domain/YuGiOhSetCatalog.hpp"
#include "ccm/services/YuGiOhSetCatalogService.hpp"
#include "ccm/services/YuGiOhSetCompletion.hpp"

#include <QWidget>

#include <vector>

namespace ccm::ui {

class SetProgressView;

class YuGiOhSetCompletionPanel : public QWidget {
    Q_OBJECT

public:
    YuGiOhSetCompletionPanel(QWidget* parent, YuGiOhSetCatalogService& catalogStore);
    void setCollection(std::vector<YuGiOhCard> cards);
    void reloadFromStore();

private:
    void rebuild();

    YuGiOhSetCatalogService& catalogStore_;
    YuGiOhSetCatalog catalog_{};
    bool loaded_{false};
    std::vector<YuGiOhCard> collection_;
    std::vector<YuGiOhSetCompletionProgress> rows_;
    std::vector<Language> languages_;
    SetProgressView* view_{nullptr};
};

}  // namespace ccm::ui
