#include "ShapeModel.h"
#include "Domain.h"
#include <QApplication>
#include <QPainter>
#include <QStyle>

ShapeModel::ShapeModel(QObject* parent, const QSqlDatabase& db) : QSqlTableModel(parent, db)
{
    setTable("shape_overview");
    const QStringList headers{"ID",         "Тип фигуры", "Связана с ID",
                              "Количество", "Ширина, px", "Высота, px"};
    for (int i = 0; i < headers.size(); ++i)
    {
        setHeaderData(i, Qt::Horizontal, headers[i]);
    }
    setSort(Id, Qt::AscendingOrder);
    select();
}

QVariant ShapeModel::data(const QModelIndex& index, int role) const
{
    if (role == Qt::DisplayRole && index.column() == Type)
    {
        return shapeName(static_cast<ShapeType>(QSqlTableModel::data(index, Qt::EditRole).toInt()));
    }
    if (role == Qt::TextAlignmentRole && index.column() != Type && index.column() != LinkedIds)
    {
        return static_cast<int>(Qt::AlignCenter);
    }
    if (role == Qt::ToolTipRole && index.column() == TypeCount)
    {
        return QStringLiteral("Количество во всей базе: 1–3 → 1 значок; 4–10 → 2; 11 и более → 3. "
                              "Фильтры число не меняют.");
    }
    return QSqlTableModel::data(index, role);
}

Qt::ItemFlags ShapeModel::flags(const QModelIndex& index) const
{
    return QSqlTableModel::flags(index) & ~Qt::ItemIsEditable;
}

void CountDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    opt.text.clear();
    const auto* widget = option.widget;
    auto* style = widget ? widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);
    const int count = index.data(Qt::EditRole).toInt();
    const auto type = static_cast<ShapeType>(
        index.sibling(index.row(), ShapeModel::Type).data(Qt::EditRole).toInt());
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const bool selected = option.state & QStyle::State_Selected;
    painter->setPen(
        QPen(selected ? option.palette.highlightedText().color() : shapeColor(type), 1.6));
    painter->setBrush(selected ? QColor(255, 255, 255, 65)
                               : QColor(shapeColor(type).red(), shapeColor(type).green(),
                                        shapeColor(type).blue(), 40));
    for (int i = 0; i < iconCount(count); ++i)
    {
        QRectF rect(option.rect.left() + 10 + i * 24, option.rect.center().y() - 8, 18, 16);
        if (type == ShapeType::Ellipse)
        {
            painter->drawEllipse(rect);
        }
        else if (type == ShapeType::Rectangle)
        {
            painter->drawRect(rect);
        }
        else
        {
            painter->drawPolygon(QPolygonF{
                rect.topLeft() + QPointF(4, 0), rect.topRight() - QPointF(4, 0),
                rect.bottomRight() - QPointF(0, 4), QPointF(rect.center().x(), rect.bottom()),
                rect.bottomLeft() - QPointF(0, 4)});
        }
    }
    painter->setPen(selected ? option.palette.highlightedText().color()
                             : option.palette.text().color());
    painter->drawText(option.rect.adjusted(86, 0, -8, 0), Qt::AlignVCenter | Qt::AlignRight,
                      QString::number(count));
    painter->restore();
}
