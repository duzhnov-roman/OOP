#pragma once
#include "Domain.h"
#include <QGraphicsObject>
#include <QGraphicsView>
#include <QGraphicsLineItem>
#include <QPainterPath>

class ShapeItem : public QGraphicsObject
{
    Q_OBJECT
  public:
    explicit ShapeItem(const ShapeRecord& record);

    int id() const
    {
        return record_.id;
    }

    QRectF boundingRect() const override;

    QPainterPath shape() const override
    {
        return outline();
    }

    virtual QPainterPath outline() const = 0;
    void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override;

    void setVisited(bool visited)
    {
        visited_ = visited;
        update();
    }

  signals:
    void positionChanged(int id);
    void positionCommitted(int id, const QPointF& position);

  protected:
    ShapeRecord record_;
    QRectF body() const;
    QVariant itemChange(GraphicsItemChange, const QVariant&) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent*) override;

  private:
    bool visited_ = false;
};

class EllipseItem final : public ShapeItem
{
  public:
    using ShapeItem::ShapeItem;
    QPainterPath outline() const override;
};

class RectangleItem final : public ShapeItem
{
  public:
    using ShapeItem::ShapeItem;
    QPainterPath outline() const override;
};

class PolygonItem final : public ShapeItem
{
  public:
    using ShapeItem::ShapeItem;
    QPainterPath outline() const override;
};

class ShapeFactory final
{
  public:
    static ShapeItem* create(const ShapeRecord&);
};

class EdgeItem final : public QGraphicsLineItem
{
  public:
    EdgeItem(const EdgeRecord&, ShapeItem* a, ShapeItem* b);

    int id() const
    {
        return record_.id;
    }

    int a() const
    {
        return record_.a;
    }

    int b() const
    {
        return record_.b;
    }

    void updateGeometry();
    void setHighlighted(bool);
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*) override;

  private:
    EdgeRecord record_;
    ShapeItem *a_, *b_;
    bool highlighted_ = false;
    QGraphicsSimpleTextItem* label_;
};

class GraphView final : public QGraphicsView
{
  public:
    using QGraphicsView::QGraphicsView;

  protected:
    void wheelEvent(QWheelEvent*) override;
};
