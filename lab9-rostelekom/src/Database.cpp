#include "Database.h"
#include <QFileInfo>
#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>
#include <cmath>
#include <stdexcept>

namespace
{
    void ensure(bool ok, const QSqlQuery& query)
    {
        if (!ok)
        {
            throw std::runtime_error(query.lastError().text().toStdString());
        }
    }

    void execute(QSqlDatabase db, const QString& sql)
    {
        QSqlQuery q(db);
        ensure(q.exec(sql), q);
    }

    void validWeight(double weight)
    {
        if (!std::isfinite(weight) || std::abs(weight) > 1000000)
        {
            throw std::invalid_argument("Вес должен быть конечным числом от -1000000 до 1000000.");
        }
    }
} 

Database::Database(const QString& path) : connectionName_(QUuid::createUuid().toString())
{
    if (path != ":memory:")
    {
        const QFileInfo info(path);
        if (!QDir().mkpath(info.absolutePath()))
        {
            throw std::runtime_error("Не удалось создать папку базы данных.");
        }
    }
    db_ = QSqlDatabase::addDatabase("QSQLITE", connectionName_);
    db_.setDatabaseName(path);
    if (!db_.open())
    {
        auto message = db_.lastError().text();
        db_ = {};
        QSqlDatabase::removeDatabase(connectionName_);
        throw std::runtime_error(message.toStdString());
    }
    try
    {
        initialize();
    }
    catch (...)
    {
        db_.close();
        db_ = {};
        QSqlDatabase::removeDatabase(connectionName_);
        throw;
    }
}

Database::~Database()
{
    db_.close();
    db_ = {};
    QSqlDatabase::removeDatabase(connectionName_);
}

void Database::initialize()
{
    execute(db_, "PRAGMA foreign_keys=ON");
    execute(db_, "PRAGMA busy_timeout=5000");
    if (!db_.transaction())
    {
        throw std::runtime_error(db_.lastError().text().toStdString());
    }
    try
    {
        execute(db_, R"(CREATE TABLE IF NOT EXISTS shapes (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        type INTEGER NOT NULL CHECK(type BETWEEN 0 AND 2),
        type_count INTEGER NOT NULL DEFAULT 0 CHECK(type_count >= 0),
        width REAL NOT NULL DEFAULT 110 CHECK(width BETWEEN 20 AND 500),
        height REAL NOT NULL DEFAULT 76 CHECK(height BETWEEN 20 AND 500)))");
        QStringList columns;
        {
            QSqlQuery query(db_);
            ensure(query.exec("PRAGMA table_info(shapes)"), query);
            while (query.next())
            {
                columns.push_back(query.value(1).toString());
            }
        }
        if (!columns.contains("width"))
        {
            execute(db_, "ALTER TABLE shapes ADD COLUMN width REAL NOT NULL DEFAULT 110 "
                         "CHECK(width BETWEEN 20 AND 500)");
        }
        if (!columns.contains("height"))
        {
            execute(db_, "ALTER TABLE shapes ADD COLUMN height REAL NOT NULL DEFAULT 76 "
                         "CHECK(height BETWEEN 20 AND 500)");
        }
        execute(db_, R"(CREATE TABLE IF NOT EXISTS edges (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        a INTEGER NOT NULL REFERENCES shapes(id) ON DELETE CASCADE,
        b INTEGER NOT NULL REFERENCES shapes(id) ON DELETE CASCADE,
        weight REAL NOT NULL CHECK(weight BETWEEN -1000000 AND 1000000),
        CHECK(a < b), UNIQUE(a,b)))");
        execute(db_, "CREATE INDEX IF NOT EXISTS shapes_type ON shapes(type)");
        execute(db_, "CREATE INDEX IF NOT EXISTS edges_b ON edges(b)");
        execute(db_, R"(CREATE TRIGGER IF NOT EXISTS shape_insert_count AFTER INSERT ON shapes BEGIN
        UPDATE shapes SET type_count=(SELECT COUNT(*) FROM shapes WHERE type=NEW.type) WHERE type=NEW.type;
        END)");
        execute(db_, R"(CREATE TRIGGER IF NOT EXISTS shape_delete_count AFTER DELETE ON shapes BEGIN
        UPDATE shapes SET type_count=(SELECT COUNT(*) FROM shapes WHERE type=OLD.type) WHERE type=OLD.type;
        END)");
        execute(
            db_,
            R"(CREATE TRIGGER IF NOT EXISTS shape_update_count AFTER UPDATE OF type ON shapes BEGIN
        UPDATE shapes SET type_count=(SELECT COUNT(*) FROM shapes WHERE type=OLD.type) WHERE type=OLD.type;
        UPDATE shapes SET type_count=(SELECT COUNT(*) FROM shapes WHERE type=NEW.type) WHERE type=NEW.type;
        END)");
        execute(db_, "DROP VIEW IF EXISTS shape_overview");
        execute(db_, R"(CREATE VIEW shape_overview AS
        SELECT s.id, s.type,
          COALESCE((SELECT group_concat(neighbor, ', ') FROM
            (SELECT CASE WHEN e.a=s.id THEN e.b ELSE e.a END AS neighbor
             FROM edges e WHERE e.a=s.id OR e.b=s.id ORDER BY neighbor)), '') AS linked_ids,
          s.type_count, s.width, s.height
        FROM shapes s)");
        execute(db_, "PRAGMA user_version=3");
        if (!db_.commit())
        {
            throw std::runtime_error(db_.lastError().text().toStdString());
        }
    }
    catch (...)
    {
        db_.rollback();
        throw;
    }
}

int Database::addShape(const ShapeRecord& s)
{
    if (static_cast<int>(s.type) < 0 || static_cast<int>(s.type) > 2 || !std::isfinite(s.width) ||
        !std::isfinite(s.height) || s.width < 20 || s.width > 500 || s.height < 20 ||
        s.height > 500 || s.sides < 3 || s.sides > 12 || !std::isfinite(s.position.x()) ||
        !std::isfinite(s.position.y()))
    {
        throw std::invalid_argument("Некорректные параметры фигуры.");
    }
    QSqlQuery q(db_);
    q.prepare("INSERT INTO shapes(type,width,height) VALUES(?,?,?)");
    q.addBindValue(static_cast<int>(s.type));
    q.addBindValue(s.width);
    q.addBindValue(s.height);
    ensure(q.exec(), q);
    return q.lastInsertId().toInt();
}

void Database::removeShape(int id)
{
    QSqlQuery q(db_);
    q.prepare("DELETE FROM shapes WHERE id=?");
    q.addBindValue(id);
    ensure(q.exec(), q);
}

int Database::addEdge(int a, int b, double weight)
{
    validWeight(weight);
    if (a == b)
    {
        throw std::invalid_argument("Нельзя связать фигуру с самой собой.");
    }
    if (a > b)
    {
        std::swap(a, b);
    }
    QSqlQuery q(db_);
    q.prepare("INSERT INTO edges(a,b,weight) VALUES(?,?,?)");
    q.addBindValue(a);
    q.addBindValue(b);
    q.addBindValue(weight);
    ensure(q.exec(), q);
    return q.lastInsertId().toInt();
}

void Database::setEdgeWeight(int id, double weight)
{
    validWeight(weight);
    QSqlQuery q(db_);
    q.prepare("UPDATE edges SET weight=? WHERE id=?");
    q.addBindValue(weight);
    q.addBindValue(id);
    ensure(q.exec(), q);
}

void Database::removeEdge(int id)
{
    QSqlQuery q(db_);
    q.prepare("DELETE FROM edges WHERE id=?");
    q.addBindValue(id);
    ensure(q.exec(), q);
}

QVector<ShapeRecord> Database::shapes() const
{
    QVector<ShapeRecord> result;
    QSqlQuery q(db_);
    ensure(q.exec("SELECT id,type,width,height FROM shapes ORDER BY id"), q);
    while (q.next())
    {
        const int slot = result.size();
        result.push_back({q.value(0).toInt(),
                          static_cast<ShapeType>(q.value(1).toInt()),
                          q.value(2).toDouble(),
                          q.value(3).toDouble(),
                          {double((slot % 3 - 1) * 240), double((slot / 3) * 180 - 90)},
                          5});
    }
    return result;
}

QVector<EdgeRecord> Database::edges() const
{
    QVector<EdgeRecord> result;
    QSqlQuery q(db_);
    ensure(q.exec("SELECT id,a,b,weight FROM edges ORDER BY id"), q);
    while (q.next())
    {
        result.push_back(
            {q.value(0).toInt(), q.value(1).toInt(), q.value(2).toInt(), q.value(3).toDouble()});
    }
    return result;
}

void Database::insertDemo()
{
    if (!shapes().isEmpty())
    {
        throw std::runtime_error("Демонстрацию можно загрузить только в пустую базу.");
    }
    if (!db_.transaction())
    {
        throw std::runtime_error(db_.lastError().text().toStdString());
    }
    try
    {
        QVector<int> ids;
        const QVector<QPointF> positions{{-310, -150}, {-30, -200}, {250, -130},
                                         {-270, 90},   {10, 50},    {280, 120}};
        for (int i = 0; i < 6; ++i)
        {
            ids.push_back(
                addShape({0, static_cast<ShapeType>(i % 3), 110, 76, positions[i], 5 + i % 3}));
        }
        addEdge(ids[0], ids[1], 4);
        addEdge(ids[0], ids[3], 2);
        addEdge(ids[1], ids[2], 3);
        addEdge(ids[1], ids[4], 6);
        addEdge(ids[2], ids[5], 5);
        addEdge(ids[3], ids[4], 1);
        addEdge(ids[4], ids[5], 7);
        addEdge(ids[1], ids[3], 8);
        if (!db_.commit())
        {
            throw std::runtime_error(db_.lastError().text().toStdString());
        }
    }
    catch (...)
    {
        db_.rollback();
        throw;
    }
}
