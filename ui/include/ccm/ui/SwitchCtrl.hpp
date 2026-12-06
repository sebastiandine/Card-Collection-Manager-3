#pragma once

#include <QAbstractButton>

namespace ccm::ui {

// Small pill toggle painted from the application palette.
class SwitchCtrl : public QAbstractButton {
    Q_OBJECT

public:
    explicit SwitchCtrl(QWidget* parent = nullptr);

    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
};

}  // namespace ccm::ui
