#pragma once

#include <QWidget>

namespace ccm::ui {

class SelectedCardHost : public QWidget {
    Q_OBJECT

public:
    explicit SelectedCardHost(QWidget* parent = nullptr) : QWidget(parent) {}

signals:
    void previewStatus(const QString& message);
};

}  // namespace ccm::ui
