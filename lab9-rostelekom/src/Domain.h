#pragma once
#include <QColor>
#include <QPointF>
#include <QString>

enum class ShapeType
{
    Ellipse = 0,
    Rectangle = 1,
    Polygon = 2
};

inline QString shapeName(ShapeType type)
{
    switch (type)
    {
        case ShapeType::Ellipse:
            return QStringLiteral("Эллипс");
        case ShapeType::Rectangle:
            return QStringLiteral("Прямоугольник");
        case ShapeType::Polygon:
            return QStringLiteral("Многоугольник");
    }
    return {};
}

inline QColor shapeColor(ShapeType type)
{
    switch (type)
    {
        case ShapeType::Ellipse:
            return QColor("#0d9488");
        case ShapeType::Rectangle:
            return QColor("#4f67d8");
        case ShapeType::Polygon:
            return QColor("#bd7820");
    }
    return Qt::gray;
}

struct ShapeRecord
{
    int id = 0;
    ShapeType type = ShapeType::Ellipse;
    double width = 100, height = 70;
    QPointF position;
    int sides = 5;
};

struct EdgeRecord
{
    int id = 0, a = 0, b = 0;
    double weight = 1;
};
