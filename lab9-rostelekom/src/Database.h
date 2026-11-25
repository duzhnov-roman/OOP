#pragma once
#include "Domain.h"
#include <QSqlDatabase>
#include <QVector>

class Database final
{
  public:
    explicit Database(const QString& path);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    QSqlDatabase connection() const
    {
        return db_;
    }

    int addShape(const ShapeRecord& shape);
    void removeShape(int id);
    int addEdge(int a, int b, double weight);
    void setEdgeWeight(int id, double weight);
    void removeEdge(int id);
    QVector<ShapeRecord> shapes() const;
    QVector<EdgeRecord> edges() const;
    void insertDemo();

  private:
    QString connectionName_;
    QSqlDatabase db_;
    void initialize();
};
