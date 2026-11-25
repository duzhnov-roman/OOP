#include "MainWindow.h"
#include "Graphics.h"
#include "ShapeModel.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGraphicsScene>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QSqlError>
#include <QStatusBar>
#include <QTableView>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace
{
    QSpinBox* spin(int min, int max, int value, const QString& name)
    {
        auto* box = new QSpinBox;
        box->setRange(min, max);
        box->setValue(value);
        box->setObjectName(name);
        return box;
    }

    QPushButton* button(const QString& text, const QString& name)
    {
        auto* result = new QPushButton(text);
        result->setObjectName(name);
        result->setCursor(Qt::PointingHandCursor);
        return result;
    }

    void fetchAll(ShapeModel* model)
    {
        while (model->canFetchMore())
        {
            model->fetchMore();
        }
    }
} // namespace

MainWindow::MainWindow(Database& database, QWidget* parent)
    : QMainWindow(parent), database_(database)
{
    setWindowTitle("GraphLab");
    resize(1200, 800);
    setMinimumSize(1000, 700);
    model_ = new ShapeModel(this, database.connection());
    scene_ = new QGraphicsScene(this);
    scene_->setObjectName("graphScene");
    timer_ = new QTimer(this);
    timer_->setInterval(600);
    buildUi();
    connect(timer_, &QTimer::timeout, this, &MainWindow::stepAlgorithm);
    connect(scene_, &QGraphicsScene::selectionChanged, this, &MainWindow::selectInTable);
    connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &MainWindow::selectInScene);
    refresh();
    fitGraph();
}

void MainWindow::buildUi()
{
    auto* central = new QWidget;
    setCentralWidget(central);
    auto* outer = new QVBoxLayout(central);
    outer->setContentsMargins(20, 14, 20, 10);
    outer->setSpacing(12);
    auto* header = new QHBoxLayout;
    header->addStretch();
    auto* demo = button("Загрузить пример", "demoButton");
    header->addWidget(demo);
    auto* fit = button("Вписать граф", "fitButton");
    header->addWidget(fit);
    outer->addLayout(header);
    connect(demo, &QPushButton::clicked, this,
            [this]
            {
                if (attempt([this] { database_.insertDemo(); }))
                {
                    resetFilters();
                    fitGraph();
                }
            });
    connect(fit, &QPushButton::clicked, this, &MainWindow::fitGraph);
    auto* body = new QHBoxLayout;
    body->setSpacing(14);
    outer->addLayout(body, 1);
    auto* sidebar = new QWidget;
    sidebar->setFixedWidth(316);
    auto* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    auto* tabs = new QTabWidget;
    tabs->setObjectName("controlTabs");
    sideLayout->addWidget(tabs, 1);
    body->addWidget(sidebar);

    auto* creation = new QWidget;
    auto* createLayout = new QVBoxLayout(creation);
    auto* form = new QFormLayout;
    shapeType_ = new QComboBox;
    shapeType_->setObjectName("shapeType");
    for (int i = 0; i < 3; ++i)
    {
        shapeType_->addItem(shapeName(static_cast<ShapeType>(i)), i);
    }
    width_ = spin(20, 500, 110, "shapeWidth");
    height_ = spin(20, 500, 76, "shapeHeight");
    sides_ = spin(3, 12, 5, "shapeSides");
    sides_->setEnabled(false);
    form->addRow("Форма", shapeType_);
    form->addRow("Ширина, px", width_);
    form->addRow("Высота, px", height_);
    form->addRow("Стороны", sides_);
    createLayout->addLayout(form);
    auto* add = button("+ Добавить фигуру", "addShapeButton");
    createLayout->addWidget(add);
    createLayout->addSpacing(12);
    auto* hide = button("Скрыть из представления", "hideShapeButton");
    createLayout->addWidget(hide);
    auto* restore = button("Показать скрытые", "restoreButton");
    createLayout->addWidget(restore);
    auto* remove = button("Удалить из базы данных", "deleteShapeButton");
    createLayout->addWidget(remove);
    createLayout->addStretch();
    tabs->addTab(creation, "Фигуры");
    connect(shapeType_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { sides_->setEnabled(shapeType_->currentData().toInt() == 2); });
    connect(add, &QPushButton::clicked, this, &MainWindow::addShape);
    connect(remove, &QPushButton::clicked, this, &MainWindow::deleteShapes);
    connect(hide, &QPushButton::clicked, this, &MainWindow::hideShapes);
    connect(restore, &QPushButton::clicked, this,
            [this]
            {
                hidden_.clear();
                refresh();
            });

    auto* connections = new QWidget;
    auto* edgeLayout = new QVBoxLayout(connections);
    auto* edgeForm = new QFormLayout;
    edgeA_ = new QComboBox;
    edgeB_ = new QComboBox;
    edgeA_->setObjectName("edgeA");
    edgeB_->setObjectName("edgeB");
    weight_ = new QDoubleSpinBox;
    weight_->setObjectName("edgeWeight");
    weight_->setRange(-1000000, 1000000);
    weight_->setDecimals(2);
    weight_->setValue(1);
    edgeForm->addRow("Фигура A", edgeA_);
    edgeForm->addRow("Фигура B", edgeB_);
    edgeForm->addRow("Вес", weight_);
    edgeLayout->addLayout(edgeForm);
    auto* addEdge = button("+ Соединить фигуры", "addEdgeButton");
    edgeLayout->addWidget(addEdge);
    auto* fromSelected = button("Взять две выбранные", "selectedEndpointsButton");
    edgeLayout->addWidget(fromSelected);
    edgeLayout->addSpacing(12);
    edgeList_ = new QComboBox;
    edgeList_->setObjectName("edgeList");
    edgeLayout->addWidget(edgeList_);
    auto* updateWeight = button("Применить вес", "updateWeightButton");
    edgeLayout->addWidget(updateWeight);
    auto* removeEdge = button("Удалить связь", "deleteEdgeButton");
    edgeLayout->addWidget(removeEdge);
    edgeLayout->addStretch();
    tabs->addTab(connections, "Связи");
    connect(addEdge, &QPushButton::clicked, this,
            [this]
            {
                if (edgeA_->currentIndex() < 0 || edgeB_->currentIndex() < 0)
                {
                    return;
                }
                if (attempt(
                        [this]
                        {
                            database_.addEdge(edgeA_->currentData().toInt(),
                                              edgeB_->currentData().toInt(), weight_->value());
                        }))
                {
                    refresh();
                }
            });
    connect(fromSelected, &QPushButton::clicked, this,
            [this]
            {
                auto ids = selectedShapeIds();
                if (ids.size() == 2)
                {
                    edgeA_->setCurrentIndex(edgeA_->findData(ids[0]));
                    edgeB_->setCurrentIndex(edgeB_->findData(ids[1]));
                }
                else
                {
                    statusBar()->showMessage("Выберите ровно две фигуры с Ctrl.", 4000);
                }
            });
    connect(updateWeight, &QPushButton::clicked, this,
            [this]
            {
                if (edgeList_->currentIndex() >= 0 &&
                    attempt(
                        [this]
                        {
                            database_.setEdgeWeight(edgeList_->currentData().toInt(),
                                                    weight_->value());
                        }))
                {
                    refresh();
                }
            });
    connect(removeEdge, &QPushButton::clicked, this,
            [this]
            {
                if (edgeList_->currentIndex() >= 0 &&
                    attempt([this] { database_.removeEdge(edgeList_->currentData().toInt()); }))
                {
                    refresh();
                }
            });
    connect(edgeList_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int)
            {
                if (edgeList_->currentIndex() >= 0)
                {
                    weight_->setValue(edgeList_->currentData(Qt::UserRole + 1).toDouble());
                }
            });

    auto* algoPage = new QWidget;
    auto* algoLayout = new QVBoxLayout(algoPage);
    algorithm_ = new QComboBox;
    algorithm_->setObjectName("algorithm");
    for (const auto& a : registry_.all())
    {
        algorithm_->addItem(QString::fromStdString(a->name()), QString::fromStdString(a->key()));
    }
    algoLayout->addWidget(algorithm_);
    auto* algoForm = new QFormLayout;
    startVertex_ = new QComboBox;
    startVertex_->setObjectName("startVertex");
    algoForm->addRow("Стартовая ID", startVertex_);
    targetVertex_ = new QComboBox;
    targetVertex_->setObjectName("targetVertex");
    targetVertex_->setToolTip(
        "BFS: кратчайший путь по числу рёбер. DFS: найденный путь без гарантии минимума.");
    algoForm->addRow("Конечная ID", targetVertex_);
    speed_ = spin(50, 5000, 600, "stepInterval");
    speed_->setSuffix(" мс");
    algoForm->addRow("Интервал", speed_);
    algoLayout->addLayout(algoForm);
    play_ = button("▶ Запустить", "playAlgorithmButton");
    algoLayout->addWidget(play_);
    auto* step = button("Один шаг", "stepAlgorithmButton");
    algoLayout->addWidget(step);
    auto* clear = button("Сбросить подсветку", "resetAlgorithmButton");
    algoLayout->addWidget(clear);
    log_ = new QPlainTextEdit;
    log_->setObjectName("algorithmLog");
    log_->setReadOnly(true);
    log_->setMinimumHeight(180);
    algoLayout->addWidget(log_, 1);
    tabs->addTab(algoPage, "Алгоритмы");
    connect(play_, &QPushButton::clicked, this, &MainWindow::playAlgorithm);
    connect(step, &QPushButton::clicked, this,
            [this]
            {
                timer_->stop();
                play_->setText("▶ Продолжить");
                stepAlgorithm();
            });
    connect(clear, &QPushButton::clicked, this, &MainWindow::resetAlgorithm);
    connect(algorithm_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int)
            {
                resetAlgorithm();
                startVertex_->setEnabled(algorithm_->currentData().toString() != "kruskal");
                const QString key = algorithm_->currentData().toString();
                targetVertex_->setEnabled(key == "bfs" || key == "dfs");
            });
    connect(startVertex_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { resetAlgorithm(); });
    connect(targetVertex_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { resetAlgorithm(); });
    connect(speed_, qOverload<int>(&QSpinBox::valueChanged), this,
            [this](int interval) { timer_->setInterval(interval); });

    auto* splitter = new QSplitter(Qt::Vertical);
    splitter->setChildrenCollapsible(false);
    body->addWidget(splitter, 1);
    auto* canvas = new QWidget;
    auto* canvasLayout = new QVBoxLayout(canvas);
    canvasLayout->setContentsMargins(0, 0, 0, 0);
    view_ = new GraphView(scene_);
    view_->setObjectName("graphView");
    view_->setRenderHint(QPainter::Antialiasing);
    view_->setDragMode(QGraphicsView::RubberBandDrag);
    view_->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    view_->setMinimumHeight(250);
    canvasLayout->addWidget(view_);
    splitter->addWidget(canvas);
    auto* dataPanel = new QWidget;
    auto* dataLayout = new QVBoxLayout(dataPanel);
    dataLayout->setContentsMargins(0, 10, 0, 0);
    auto* filters = new QHBoxLayout;
    ids_ = new QLineEdit;
    ids_->setObjectName("filterIds");
    ids_->setPlaceholderText("ID: 1, 3, 5-8");
    ids_->setMinimumWidth(150);
    filterType_ = new QComboBox;
    filterType_->setObjectName("filterType");
    filterType_->addItem("Все типы", -1);
    for (int i = 0; i < 3; ++i)
    {
        filterType_->addItem(shapeName(static_cast<ShapeType>(i)), i);
    }
    minCount_ = spin(0, 1000000, 0, "filterMinCount");
    maxCount_ = spin(0, 1000000, 0, "filterMaxCount");
    maxCount_->setSpecialValueText("∞");
    minCount_->setToolTip("Минимум фигур такого типа во всей базе");
    maxCount_->setToolTip("Максимум фигур такого типа во всей базе; 0 — без ограничения");
    auto* apply = button("Применить", "applyFilterButton");
    auto* reset = button("Сброс", "resetFilterButton");
    filters->addWidget(ids_, 2);
    filters->addWidget(filterType_, 2);
    filters->addWidget(new QLabel("Число типа:"));
    filters->addWidget(minCount_, 1);
    filters->addWidget(new QLabel("—"));
    filters->addWidget(maxCount_, 1);
    filters->addWidget(apply);
    filters->addWidget(reset);
    dataLayout->addLayout(filters);
    filterError_ = new QLabel;
    filterError_->setObjectName("filterError");
    filterError_->setWordWrap(true);
    filterError_->hide();
    dataLayout->addWidget(filterError_);
    table_ = new QTableView;
    table_->setObjectName("shapeTable");
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->setSortingEnabled(true);
    table_->setAlternatingRowColors(true);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(42);
    table_->setItemDelegateForColumn(ShapeModel::TypeCount, new CountDelegate(table_));
    table_->setColumnWidth(0, 58);
    table_->setColumnWidth(1, 155);
    table_->setColumnWidth(2, 200);
    table_->setColumnWidth(ShapeModel::TypeCount, 150);
    table_->setColumnWidth(ShapeModel::Width, 100);
    table_->setColumnWidth(ShapeModel::Height, 100);
    table_->horizontalHeader()->setStretchLastSection(true);
    dataLayout->addWidget(table_, 1);
    table_->sortByColumn(ShapeModel::Id, Qt::AscendingOrder);
    splitter->addWidget(dataPanel);
    splitter->setSizes({410, 390});
    connect(apply, &QPushButton::clicked, this, &MainWindow::applyFilters);
    connect(ids_, &QLineEdit::returnPressed, this, &MainWindow::applyFilters);
    connect(reset, &QPushButton::clicked, this, &MainWindow::resetFilters);
}

bool MainWindow::attempt(const std::function<void()>& action)
{
    try
    {
        action();
        return true;
    }
    catch (const std::exception& e)
    {
        QMessageBox::warning(this, "Операция не выполнена", QString::fromUtf8(e.what()));
        return false;
    }
}

void MainWindow::refresh(int selectId)
{
    synchronizing_ = true;
    QString filter = activeFilter_;
    if (!hidden_.isEmpty())
    {
        QStringList ids;
        for (int id : hidden_)
        {
            ids << QString::number(id);
        }
        if (!filter.isEmpty())
        {
            filter += " AND ";
        }
        filter += "id NOT IN (" + ids.join(',') + ")";
    }
    model_->setFilter(filter);
    if (!model_->select())
    {
        synchronizing_ = false;
        throw std::runtime_error(model_->lastError().text().toStdString());
    }
    fetchAll(model_);
    synchronizing_ = false;
    rebuildScene();
    rebuildChoices();
    if (selectId >= 0 && shapes_.contains(selectId))
    {
        shapes_[selectId]->setSelected(true);
    }
}

void MainWindow::rebuildScene()
{
    resetAlgorithm();
    synchronizing_ = true;
    // Edges refer to shapes; destroy them first, then the vertices.
    for (auto it = shapes_.cbegin(); it != shapes_.cend(); ++it)
    {
        layout_[it.key()].position = it.value()->pos();
    }
    qDeleteAll(edges_);
    edges_.clear();
    qDeleteAll(shapes_);
    shapes_.clear();
    scene_->clear();
    QSet<int> visible;
    for (int row = 0; row < model_->rowCount(); ++row)
    {
        visible.insert(model_->index(row, ShapeModel::Id).data().toInt());
    }
    for (auto record : database_.shapes())
    {
        if (visible.contains(record.id))
        {
            if (layout_.contains(record.id))
            {
                record = layout_[record.id];
            }
            else
            {
                layout_[record.id] = record;
            }
            auto* item = ShapeFactory::create(record);
            shapes_[record.id] = item;
            scene_->addItem(item);
            connect(item, &ShapeItem::positionChanged, this,
                    [this](int id)
                    {
                        for (auto* edge : edges_)
                        {
                            if (edge->a() == id || edge->b() == id)
                            {
                                edge->updateGeometry();
                            }
                        }
                    });
            connect(item, &ShapeItem::positionCommitted, this,
                    [this](int id, const QPointF& p) { layout_[id].position = p; });
        }
    }
    for (const auto& record : database_.edges())
    {
        if (shapes_.contains(record.a) && shapes_.contains(record.b))
        {
            auto* item = new EdgeItem(record, shapes_[record.a], shapes_[record.b]);
            edges_[record.id] = item;
            scene_->addItem(item);
        }
    }
    QRectF area = scene_->itemsBoundingRect().adjusted(-300, -250, 300, 250);
    scene_->setSceneRect(area.united(QRectF(-650, -400, 1300, 800)));
    synchronizing_ = false;
}

void MainWindow::rebuildChoices()
{
    const int oldA = edgeA_->currentData().toInt(), oldB = edgeB_->currentData().toInt(),
              oldStart = startVertex_->currentData().toInt(),
              oldTarget =
                  targetVertex_->currentIndex() >= 0 ? targetVertex_->currentData().toInt() : -1,
              oldEdge = edgeList_->currentData().toInt();
    QSignalBlocker blockStart(startVertex_), blockTarget(targetVertex_), blockEdges(edgeList_);
    edgeA_->clear();
    edgeB_->clear();
    startVertex_->clear();
    targetVertex_->clear();
    targetVertex_->addItem("Вся компонента", -1);
    edgeList_->clear();
    for (auto it = shapes_.cbegin(); it != shapes_.cend(); ++it)
    {
        const auto text = QString("Фигура #%1").arg(it.key());
        edgeA_->addItem(text, it.key());
        edgeB_->addItem(text, it.key());
        startVertex_->addItem(text, it.key());
        targetVertex_->addItem(text, it.key());
    }
    if (edgeA_->findData(oldA) >= 0)
    {
        edgeA_->setCurrentIndex(edgeA_->findData(oldA));
    }
    if (edgeB_->findData(oldB) >= 0)
    {
        edgeB_->setCurrentIndex(edgeB_->findData(oldB));
    }
    else if (edgeB_->count() > 1)
    {
        edgeB_->setCurrentIndex(1);
    }
    if (startVertex_->findData(oldStart) >= 0)
    {
        startVertex_->setCurrentIndex(startVertex_->findData(oldStart));
    }
    if (targetVertex_->findData(oldTarget) >= 0)
    {
        targetVertex_->setCurrentIndex(targetVertex_->findData(oldTarget));
    }
    for (const auto& edge : database_.edges())
    {
        if (edges_.contains(edge.id))
        {
            edgeList_->addItem(
                QString("#%1 — #%2  (вес %3)").arg(edge.a).arg(edge.b).arg(edge.weight), edge.id);
            edgeList_->setItemData(edgeList_->count() - 1, edge.weight, Qt::UserRole + 1);
        }
    }
    if (edgeList_->findData(oldEdge) >= 0)
    {
        edgeList_->setCurrentIndex(edgeList_->findData(oldEdge));
    }
    if (edgeList_->currentIndex() >= 0)
    {
        weight_->setValue(edgeList_->currentData(Qt::UserRole + 1).toDouble());
    }
}

void MainWindow::applyFilters()
{
    QStringList clauses;
    const QString input = ids_->text().trimmed();
    if (!input.isEmpty())
    {
        QStringList ranges;
        const QRegularExpression expression("^([1-9][0-9]{0,8})(?:\\s*-\\s*([1-9][0-9]{0,8}))?$");
        for (const auto& token : input.split(','))
        {
            const auto match = expression.match(token.trimmed());
            if (!match.hasMatch())
            {
                filterError_->setText(
                    "ID задаются положительными числами и диапазонами: 1, 3, 5-8.");
                filterError_->show();
                return;
            }
            const int first = match.captured(1).toInt(),
                      last = match.captured(2).isEmpty() ? first : match.captured(2).toInt();
            if (first > last)
            {
                filterError_->setText("Начало диапазона ID должно быть не больше конца.");
                filterError_->show();
                return;
            }
            ranges << QString("id BETWEEN %1 AND %2").arg(first).arg(last);
        }
        clauses << "(" + ranges.join(" OR ") + ")";
    }
    if (maxCount_->value() != 0 && minCount_->value() > maxCount_->value())
    {
        filterError_->setText("Минимальное количество не должно превышать максимальное.");
        filterError_->show();
        return;
    }
    if (filterType_->currentData().toInt() >= 0)
    {
        clauses << QString("type=%1").arg(filterType_->currentData().toInt());
    }
    clauses << QString("type_count >= %1").arg(minCount_->value());
    if (maxCount_->value() > 0)
    {
        clauses << QString("type_count <= %1").arg(maxCount_->value());
    }
    filterError_->hide();
    activeFilter_ = clauses.join(" AND ");
    refresh();
}

void MainWindow::resetFilters()
{
    ids_->clear();
    filterType_->setCurrentIndex(0);
    minCount_->setValue(0);
    maxCount_->setValue(0);
    hidden_.clear();
    applyFilters();
}

QList<int> MainWindow::selectedShapeIds() const
{
    QList<int> ids;
    for (auto* item : scene_->selectedItems())
    {
        if (auto* shape = dynamic_cast<ShapeItem*>(item))
        {
            ids << shape->id();
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

void MainWindow::selectInTable()
{
    if (synchronizing_)
    {
        return;
    }
    synchronizing_ = true;
    table_->clearSelection();
    const auto ids = selectedShapeIds();
    for (int row = 0; row < model_->rowCount(); ++row)
    {
        if (ids.contains(model_->index(row, 0).data().toInt()))
        {
            table_->selectionModel()->select(model_->index(row, 0), QItemSelectionModel::Select |
                                                                        QItemSelectionModel::Rows);
        }
    }
    for (auto* selected : scene_->selectedItems())
    {
        if (auto* edge = dynamic_cast<EdgeItem*>(selected))
        {
            edgeList_->setCurrentIndex(edgeList_->findData(edge->id()));
        }
    }
    synchronizing_ = false;
}

void MainWindow::selectInScene()
{
    if (synchronizing_)
    {
        return;
    }
    synchronizing_ = true;
    scene_->clearSelection();
    for (const auto& index : table_->selectionModel()->selectedRows())
    {
        int id = model_->index(index.row(), 0).data().toInt();
        if (shapes_.contains(id))
        {
            shapes_[id]->setSelected(true);
        }
    }
    synchronizing_ = false;
}

void MainWindow::addShape()
{
    ShapeRecord record;
    record.type = static_cast<ShapeType>(shapeType_->currentData().toInt());
    record.width = width_->value();
    record.height = height_->value();
    record.sides = sides_->value();
    // A small deterministic offset prevents consecutive vertices from covering one another.
    const int slot = database_.shapes().size() % 9;
    record.position = view_->mapToScene(view_->viewport()->rect().center()) +
                      QPointF((slot % 3 - 1) * 75, (slot / 3 - 1) * 65);
    int id = -1;
    if (attempt([&] { id = database_.addShape(record); }))
    {
        record.id = id;
        layout_[id] = record;
        refresh(id);
        if (!shapes_.contains(id))
        {
            statusBar()->showMessage(
                QString("Фигура #%1 сохранена, но скрыта текущим фильтром.").arg(id), 5000);
        }
    }
}

void MainWindow::deleteShapes()
{
    const auto ids = selectedShapeIds();
    if (ids.isEmpty())
    {
        statusBar()->showMessage("Сначала выберите фигуру на сцене или строку таблицы.", 4000);
        return;
    }
    if (attempt(
            [&]
            {
                for (int id : ids)
                {
                    database_.removeShape(id);
                }
            }))
    {
        for (int id : ids)
        {
            hidden_.remove(id);
        }
        refresh();
        for (int id : ids)
        {
            layout_.remove(id);
        }
    }
}

void MainWindow::hideShapes()
{
    const auto ids = selectedShapeIds();
    for (int id : ids)
    {
        hidden_.insert(id);
    }
    refresh();
}

graph::Graph MainWindow::visibleGraph() const
{
    graph::Graph graph;
    for (auto it = shapes_.cbegin(); it != shapes_.cend(); ++it)
    {
        graph.vertices.push_back(it.key());
    }
    for (const auto& edge : database_.edges())
    {
        if (edges_.contains(edge.id))
        {
            graph.edges.push_back({edge.id, edge.a, edge.b, edge.weight});
        }
    }
    return graph;
}

void MainWindow::resetAlgorithm()
{
    timer_->stop();
    result_ = {};
    path_ = {};
    nextStep_ = 0;
    hasResult_ = false;
    for (auto* shape : shapes_)
    {
        shape->setVisited(false);
    }
    for (auto* edge : edges_)
    {
        edge->setHighlighted(false);
    }
    if (log_)
    {
        log_->clear();
    }
    if (play_)
    {
        play_->setText("▶ Запустить");
    }
}

bool MainWindow::prepareAlgorithm()
{
    if (hasResult_)
    {
        return true;
    }
    if (shapes_.isEmpty())
    {
        log_->setPlainText("Добавьте фигуры или измените фильтр: видимый граф пуст.");
        return false;
    }
    const auto* algorithm = registry_.find(algorithm_->currentData().toString().toStdString());
    if (!algorithm)
    {
        return false;
    }
    if (!attempt(
            [&]
            {
                const auto visible = visibleGraph();
                const int start = startVertex_->currentData().toInt();
                result_ = algorithm->run(visible, start);
                if (targetVertex_->isEnabled() && targetVertex_->currentData().toInt() >= 0)
                {
                    path_ = graph::traceTraversalPath(visible, result_, start,
                                                      targetVertex_->currentData().toInt());
                }
            }))
    {
        return false;
    }
    nextStep_ = 0;
    hasResult_ = true;
    log_->setPlainText(QString::fromStdString(algorithm->name()) + "\n");
    return true;
}

void MainWindow::stepAlgorithm()
{
    if (!prepareAlgorithm())
    {
        return;
    }
    if (nextStep_ < result_.steps.size())
    {
        const auto& step = result_.steps[nextStep_++];
        if (shapes_.contains(step.vertex))
        {
            shapes_[step.vertex]->setVisited(true);
        }
        if (edges_.contains(step.edge))
        {
            auto* edge = edges_[step.edge];
            edge->setHighlighted(true);
            shapes_[edge->a()]->setVisited(true);
            shapes_[edge->b()]->setVisited(true);
        }
        log_->appendPlainText(QString("%1. %2")
                                  .arg(static_cast<qulonglong>(nextStep_))
                                  .arg(QString::fromStdString(step.description)));
        if (nextStep_ == result_.steps.size())
        {
            timer_->stop();
            play_->setText("↻ Повторить");
            QStringList order;
            for (int id : result_.order)
            {
                order << QString::number(id);
            }
            log_->appendPlainText("\n" + QString::fromStdString(result_.summary));
            if (!order.isEmpty())
            {
                log_->appendPlainText("Вершины: " + order.join(" → "));
            }
            showTraversalPath();
        }
    }
}

void MainWindow::showTraversalPath()
{
    if (!targetVertex_->isEnabled() || targetVertex_->currentData().toInt() < 0)
    {
        return;
    }
    if (path_.length < 0)
    {
        log_->appendPlainText(QString("Путь #%1 → #%2 не найден.")
                                  .arg(startVertex_->currentData().toInt())
                                  .arg(targetVertex_->currentData().toInt()));
        return;
    }

    for (auto* shape : shapes_)
    {
        shape->setVisited(false);
    }
    for (auto* edge : edges_)
    {
        edge->setHighlighted(false);
    }
    QStringList route;
    for (int id : path_.vertices)
    {
        route << QString::number(id);
        shapes_[id]->setVisited(true);
    }
    for (int id : path_.edges)
    {
        edges_[id]->setHighlighted(true);
    }

    const bool shortest = algorithm_->currentData().toString() == "bfs";
    log_->appendPlainText((shortest ? "Кратчайший путь BFS: " : "Путь DFS: ") + route.join(" → "));
    if (shortest)
    {
        log_->appendPlainText(QString("Минимальное расстояние (в рёбрах): %1. Веса не учитываются.")
                                  .arg(path_.length));
    }
    else
    {
        log_->appendPlainText(QString("Число рёбер в пути DFS: %1. Минимальность не гарантируется.")
                                  .arg(path_.length));
    }
}

void MainWindow::playAlgorithm()
{
    if (timer_->isActive())
    {
        timer_->stop();
        play_->setText("▶ Продолжить");
        return;
    }
    if (hasResult_ && nextStep_ >= result_.steps.size())
    {
        resetAlgorithm();
    }
    if (!prepareAlgorithm())
    {
        return;
    }
    timer_->start(speed_->value());
    play_->setText("Ⅱ Пауза");
    stepAlgorithm();
}

void MainWindow::fitGraph()
{
    view_->resetTransform();
    if (shapes_.isEmpty())
    {
        view_->centerOn(0, 0);
    }
    else
    {
        view_->fitInView(scene_->itemsBoundingRect().adjusted(-65, -65, 65, 65),
                         Qt::KeepAspectRatio);
    }
    if (view_->transform().m11() > 1.4)
    {
        view_->resetTransform();
        view_->scale(1.4, 1.4);
    }
}
