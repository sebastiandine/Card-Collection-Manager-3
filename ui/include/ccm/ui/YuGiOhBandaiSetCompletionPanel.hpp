#pragma once

#include "ccm/domain/YuGiOhBandaiCard.hpp"
#include "ccm/domain/YuGiOhBandaiSetCatalog.hpp"
#include "ccm/services/YuGiOhBandaiSetCatalogService.hpp"
#include "ccm/services/YuGiOhBandaiSetCompletion.hpp"

#include <QWidget>

#include <vector>

namespace ccm::ui {

class SetProgressView;

class YuGiOhBandaiSetCompletionPanel : public QWidget {
    Q_OBJECT

public:
    YuGiOhBandaiSetCompletionPanel(QWidget* parent, YuGiOhBandaiSetCatalogService& catalogStore);
    void setCollection(std::vector<YuGiOhBandaiCard> cards);
    void reloadFromStore();

private:
    void rebuild();

    YuGiOhBandaiSetCatalogService& catalogStore_;
    YuGiOhBandaiSetCatalog catalog_{};
    bool loaded_{false};
    std::vector<YuGiOhBandaiCard> collection_;
    std::vector<YuGiOhBandaiSetCompletionProgress> rows_;
    std::vector<Language> languages_;
    SetProgressView* view_{nullptr};
};

}  // namespace ccm::ui
