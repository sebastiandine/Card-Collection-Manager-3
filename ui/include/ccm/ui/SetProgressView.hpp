#pragma once

#include <QLabel>
#include <QStringList>
#include <QWidget>

#include <string>
#include <vector>

class QComboBox;
class QListWidget;
class QStackedWidget;

namespace ccm::ui {

struct ProgressRow {
    std::string title;
    std::string counts;
    int percent{0};
};

struct ChecklistRow {
    std::string text;
    bool owned{false};
};

// Grid of in-progress sets plus a checklist page. The game panel fills the rows.
class SetProgressView : public QWidget {
    Q_OBJECT

public:
    explicit SetProgressView(QWidget* parent = nullptr);

    void setFilterChoices(const QString& label, const QStringList& choices, int selected);
    void setSecondFilter(const QString& label, const QStringList& choices, int selected);
    void clearSecondFilter();
    void showMessage(const QString& message);
    void setRows(const std::vector<ProgressRow>& rows);
    void showChecklist(const QString& title, const std::vector<ChecklistRow>& rows);

    [[nodiscard]] int filterIndex() const;
    [[nodiscard]] int secondFilterIndex() const;

signals:
    void filtersChanged();
    void rowActivated(int index);

private:
    QComboBox* filter_{nullptr};
    QComboBox* second_{nullptr};
    QWidget* secondHost_{nullptr};
    QStackedWidget* pages_{nullptr};
    QListWidget* tiles_{nullptr};
    QListWidget* checklist_{nullptr};
    QLabel* empty_{nullptr};
    QLabel* checklistTitle_{nullptr};
};

}  // namespace ccm::ui
