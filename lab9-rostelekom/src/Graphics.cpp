#include "Graphics.h"
#include <QApplication>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QWheelEvent>
#include <cmath>
#include <stdexcept>

ShapeItem::ShapeItem(const ShapeRecord& record) : record_(record)
{
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setCacheMode(DeviceCoordinateCache);
    setZValue(1);
    setToolTip(QString("#%1 · %2\n%3 × %4 · Перетащите для перемещения")
                   .arg(record.id)
                   .arg(shapeName(record.type))
                   .arg(record.width)
                   .arg(record.height));
    setPos(record.position);
}

QRectF ShapeItem::body() const
{
    return {-record_.width / 2, -record_.height / 2, record_.width, record_.height};
}

QRectF ShapeItem::boundingRect() const
{
    return body().adjusted(-6, -6, 6, 6);
}

void ShapeItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    p->setRenderHint(QPainter::Antialiasing);
    auto color = shapeColor(record_.type);
    if (visited_)
    {
        color = QColor("#e07825");
    }
    const QColor tint(255 - (255 - color.red()) / 6, 255 - (255 - color.green()) / 6,
                      255 - (255 - color.blue()) / 6);
    p->setBrush(visited_ ? QColor("#fff0db") : tint);
    p->setPen(QPen(isSelected() ? QColor("#152a52") : color, isSelected() ? 3.5 : 2));
    p->drawPath(outline());
    if (isSelected())
    {
        p->setPen(QPen(QColor("#4f67d8"), 1, Qt::DashLine));
        p->setBrush(Qt::NoBrush);
        p->drawRect(body().adjusted(-4, -4, 4, 4));
    }
    p->setPen(QColor("#14243c"));
    QFont font = p->font();
    font.setBold(true);
    font.setPointSize(11);
    p->setFont(font);
    p->drawText(body(), Qt::AlignCenter, QString("#%1").arg(record_.id));
}

QVariant ShapeItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged)
    {
        emit positionChanged(record_.id);
    }
    return QGraphicsObject::itemChange(change, value);
}

void ShapeItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    QGraphicsObject::mouseReleaseEvent(event);
    emit positionCommitted(record_.id, pos());
}

QPainterPath EllipseItem::outline() const
{
    QPainterPath p;
    p.addEllipse(body());
    return p;
}

QPainterPath RectangleItem::outline() const
{
    QPainterPath p;
    p.addRect(body());
    return p;
}

QPainterPath PolygonItem::outline() const
{
    QPolygonF polygon;
    constexpr double pi = 3.14159265358979323846;
    for (int i = 0; i < record_.sides; ++i)
    {
        const double angle = -pi / 2 + 2 * pi * i / record_.sides;
        polygon << QPointF(std::cos(angle) * record_.width / 2,
                           std::sin(angle) * record_.height / 2);
    }
    QPainterPath p;
    p.addPolygon(polygon);
    p.closeSubpath();
    return p;
}

ShapeItem* ShapeFactory::create(const ShapeRecord& record)
{
    switch (record.type)
    {
        case ShapeType::Ellipse:
            return new EllipseItem(record);
        case ShapeType::Rectangle:
            return new RectangleItem(record);
        case ShapeType::Polygon:
            return new PolygonItem(record);
    }
    throw std::invalid_argument("Unknown shape type");
}

EdgeItem::EdgeItem(const EdgeRecord& record, ShapeItem* a, ShapeItem* b)
    : record_(record), a_(a), b_(b)
{
    setZValue(-1);
    setFlag(ItemIsSelectable);
    setPen(QPen(QApplication::palette().color(QPalette::Text), 2));
    setToolTip(QString("Ребро #%1: #%2 — #%3, вес %4")
                   .arg(record.id)
                   .arg(record.a)
                   .arg(record.b)
                   .arg(record.weight));
    label_ = new QGraphicsSimpleTextItem(QString::number(record.weight), this);
    label_->setBrush(QApplication::palette().color(QPalette::Text));
    label_->setFlag(ItemIgnoresTransformations);
    QFont font;
    font.setPointSize(10);
    font.setBold(true);
    label_->setFont(font);
    updateGeometry();
}

void EdgeItem::updateGeometry()
{
    // Endpoints follow the actual outline, rather than crossing the vertex labels.
    auto border = [](ShapeItem* item, const QPointF& toward)
    {
        const QPointF delta = toward - item->pos();
        if (std::hypot(delta.x(), delta.y()) < 0.01)
        {
            return item->pos();
        }
        double low = 0, high = 1;
        const auto path = item->outline();
        for (int i = 0; i < 25; ++i)
        {
            double middle = (low + high) / 2;
            if (path.contains(delta * middle))
            {
                low = middle;
            }
            else
            {
                high = middle;
            }
        }
        return item->pos() + delta * low;
    };
    setLine(QLineF(border(a_, b_->pos()), border(b_, a_->pos())));
    const QPointF middle = (line().p1() + line().p2()) / 2;
    label_->setPos(middle - QPointF(label_->boundingRect().width() / 2, 20));
}

void EdgeItem::setHighlighted(bool value)
{
    highlighted_ = value;
    update();
}

QRectF EdgeItem::boundingRect() const
{
    return QGraphicsLineItem::boundingRect().adjusted(-7, -7, 7, 7);
}

QPainterPath EdgeItem::shape() const
{
    QPainterPath path;
    path.moveTo(line().p1());
    path.lineTo(line().p2());
    QPainterPathStroker stroker;
    stroker.setWidth(12);
    return stroker.createStroke(path);
}

void EdgeItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    p->setRenderHint(QPainter::Antialiasing);
    const auto palette = QApplication::palette();
    const QColor color =
        palette.color(highlighted_ || isSelected() ? QPalette::Highlight : QPalette::Text);
    p->setPen(QPen(color, highlighted_ || isSelected() ? 4 : 2));
    p->drawLine(line());
}

void GraphView::wheelEvent(QWheelEvent* event)
{
    const double factor = event->angleDelta().y() > 0 ? 1.15 : 1 / 1.15;
    const double target = transform().m11() * factor;
    if (target >= 0.15 && target <= 4)
    {
        scale(factor, factor);
    }
    event->accept();
}
