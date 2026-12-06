#pragma once

#include <QAbstractTableModel>
#include <QPixmap>
#include <QString>
#include <QVariant>

namespace ccm::ui {

class ICardTableSource {
public:
    virtual ~ICardTableSource() = default;

    [[nodiscard]] virtual int rowCount() const = 0;
    [[nodiscard]] virtual int columnCount() const = 0;
    [[nodiscard]] virtual QString headerText(int column) const = 0;
    [[nodiscard]] virtual QString cellText(int row, int column) const = 0;
    [[nodiscard]] virtual bool isIconColumn(int column) const = 0;
    [[nodiscard]] virtual bool iconVisible(int row, int column) const = 0;
    [[nodiscard]] virtual QPixmap iconPixmap(int column, bool selected) const = 0;
    [[nodiscard]] virtual Qt::Alignment columnAlignment(int column) const = 0;
};

class CardTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    explicit CardTableModel(ICardTableSource* source, QObject* parent = nullptr);

    void reload();

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;

private:
    ICardTableSource* source_;
};

}  // namespace ccm::ui
