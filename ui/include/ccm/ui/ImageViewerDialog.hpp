#pragma once

#include <QDialog>

#include <filesystem>
#include <vector>

class QLabel;
class QPushButton;

namespace ccm::ui {

class ImageViewerDialog : public QDialog {
    Q_OBJECT

public:
    ImageViewerDialog(QWidget* parent, std::vector<std::filesystem::path> imagePaths,
                      std::size_t startIndex);

private:
    void showIndex(std::size_t index);

    std::vector<std::filesystem::path> paths_;
    std::size_t index_{0};
    QLabel* imageLabel_{nullptr};
    QLabel* caption_{nullptr};
    QPushButton* prevButton_{nullptr};
    QPushButton* nextButton_{nullptr};
};

}  // namespace ccm::ui
