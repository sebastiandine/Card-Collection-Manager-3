#pragma once

#include <QDialog>
#include <QString>

#include <string_view>

class QLabel;
class QPushButton;

namespace ccm::ui {

class VariantImagePreviewDialog : public QDialog {
    Q_OBJECT

public:
    explicit VariantImagePreviewDialog(QWidget* parent = nullptr);

    void setCaption(const QString& caption);
    void setImageBytes(std::string_view bytes);
    void clearImage();
    void setNavigationEnabled(bool enabled);
    void repositionBesideParent();

signals:
    void previousRequested();
    void nextRequested();

private:
    QLabel* imageLabel_{nullptr};
    QLabel* caption_{nullptr};
    QPushButton* prevButton_{nullptr};
    QPushButton* nextButton_{nullptr};
};

}  // namespace ccm::ui
