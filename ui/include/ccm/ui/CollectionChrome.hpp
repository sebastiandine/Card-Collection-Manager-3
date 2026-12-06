#pragma once

#include <QWidget>

class QLineEdit;
class QSplitter;
class QToolButton;

namespace ccm::ui {

// Single Cards tab (toolbar + splitter) plus a second page the game fills.
class CollectionChrome : public QWidget {
    Q_OBJECT

public:
    CollectionChrome(const QString& secondTabTitle, QWidget* parent = nullptr);

    [[nodiscard]] QSplitter* cardSplitter() const noexcept { return splitter_; }
    [[nodiscard]] QWidget* secondPage() const noexcept { return secondPage_; }
    void setEditVisible(bool visible);
    void setFilterText(const QString& text);
    [[nodiscard]] QString filterText() const;
    void refreshToolbarIcons();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void addRequested();
    void editRequested();
    void deleteRequested();
    void filterChanged(const QString& text);
    void selectionNudged(int delta);

private:
    QSplitter* splitter_{nullptr};
    QWidget* secondPage_{nullptr};
    QToolButton* addButton_{nullptr};
    QToolButton* editButton_{nullptr};
    QToolButton* deleteButton_{nullptr};
    QLineEdit* filter_{nullptr};
};

}  // namespace ccm::ui
