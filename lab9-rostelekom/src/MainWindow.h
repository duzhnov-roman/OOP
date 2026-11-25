#pragma once
#include "Database.h"
#include "Algorithms.h"
#include <QMainWindow>
#include <QMap>
#include <QSet>
#include <functional>

class ShapeModel;
class ShapeItem;
class EdgeItem;
class GraphView;
class QGraphicsScene;
class QTableView;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QLineEdit;
class QLabel;
class QPlainTextEdit;
class QTimer;
class QPushButton;

class MainWindow final : public QMainWindow
{
    Q_OBJECT
  public:
    explicit MainWindow(Database& database, QWidget* parent = nullptr);

  private:
    Database& database_;
    ShapeModel* model_;
    QGraphicsScene* scene_;
    GraphView* view_;
    QTableView* table_;
    QComboBox *shapeType_, *filterType_, *edgeA_, *edgeB_, *edgeList_, *algorithm_, *startVertex_,
        *targetVertex_;
    QSpinBox *width_, *height_, *sides_, *minCount_, *maxCount_, *speed_;
    QDoubleSpinBox* weight_;
    QLineEdit* ids_;
    QLabel* filterError_;
    QPlainTextEdit* log_;
    QPushButton* play_;
    QTimer* timer_;
    QMap<int, ShapeItem*> shapes_;
    QMap<int, ShapeRecord> layout_;
    QMap<int, EdgeItem*> edges_;
    QSet<int> hidden_;
    graph::AlgorithmRegistry registry_;
    graph::Result result_;
    graph::TraversalPath path_;
    std::size_t nextStep_ = 0;
    bool synchronizing_ = false, hasResult_ = false;
    QString activeFilter_;
    void buildUi();
    bool attempt(const std::function<void()>&);
    void refresh(int selectId = -1);
    void rebuildScene();
    void rebuildChoices();
    void applyFilters();
    void resetFilters();
    QList<int> selectedShapeIds() const;
    void selectInTable();
    void selectInScene();
    void addShape();
    void deleteShapes();
    void hideShapes();
    graph::Graph visibleGraph() const;
    void resetAlgorithm();
    bool prepareAlgorithm();
    void stepAlgorithm();
    void showTraversalPath();
    void playAlgorithm();
    void fitGraph();
};
