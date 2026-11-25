#pragma once
#include <QSqlTableModel>
#include <QStyledItemDelegate>

class ShapeModel final : public QSqlTableModel
{
  public:
    enum Column
    {
        Id,
        Type,
        LinkedIds,
        TypeCount,
        Width,
        Height
    };

    ShapeModel(QObject* parent, const QSqlDatabase& db);
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
};

class CountDelegate final : public QStyledItemDelegate
{
  public:
    using QStyledItemDelegate::QStyledItemDelegate;

    static int iconCount(int count)
    {
        return count <= 0 ? 0 : count <= 3 ? 1 : count <= 10 ? 2 : 3;
    }

    void paint(QPainter*, const QStyleOptionViewItem&, const QModelIndex&) const override;

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return {150, 42};
    }
};
