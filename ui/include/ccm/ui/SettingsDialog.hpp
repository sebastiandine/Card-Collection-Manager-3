#pragma once

#include "ccm/services/ConfigService.hpp"

#include <QDialog>

class QComboBox;
class QLineEdit;

namespace ccm::ui {

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    SettingsDialog(QWidget* parent, ConfigService& config);

private:
    ConfigService& config_;
    QLineEdit* dataDir_{nullptr};
    QComboBox* defaultGame_{nullptr};
    QComboBox* theme_{nullptr};
};

}  // namespace ccm::ui
