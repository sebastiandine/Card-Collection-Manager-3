#pragma once

#include <QWidget>

namespace ccm::ui {

// Non-template QObject base so card tables can emit signals without moc on a
// class template.
class CardListHost : public QWidget {
    Q_OBJECT

public:
    explicit CardListHost(QWidget* parent = nullptr) : QWidget(parent) {}

signals:
    void cardSelectionChanged();
    void cardActivated();
    void statusMessage(const QString& message);
};

}  // namespace ccm::ui
