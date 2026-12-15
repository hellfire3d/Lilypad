#pragma once
#include "grid_tiles.h"
#include <functional>
#include <QMatrix4x4>
#include <QWidget>
#include <set>

class Viewport;
class QComboBox;
class QLabel;
class QTreeWidget;

class GridEditor final : public QWidget {
    struct Tile {
        int index,x,z,layer,count;
        unsigned flags;
        std::vector<Vec> corners;
        float height;
    };
    struct Shape {
        int index;
        QPolygonF polygon;
        float depth;
    };
    struct Surface { const char* label; unsigned bits; QColor color; };
    static const std::vector<Surface> surfaces;
    static int category(unsigned);
    Viewport* view;
    const Document& doc;
    QWidget* map;
    QComboBox* layers;
    QTreeWidget* legend;
    QLabel *details,*summary;
    QAction *select,*paint,*sample,*fill,*apply,*focus;
    QAction* draw;
    class QSpinBox* heightBox;
    class QCheckBox* snap;
    std::set<GridCell> occupied,pending;
    std::map<GridCell,GridLayer> targets;
    std::optional<GridCell> cursorCell,firstCell,lastCell;
    QMatrix4x4 projection;
    QRect drawExtent;
    QTransform mapTransform() const;
    void setupDraw(class QVBoxLayout*);
    void updateTargets();
    GridLayer placement(GridCell) const;
    void drawAt(QWidget*,QPointF,bool);
    void finishDraw();
    void drawLattice(class QPainter&);
    void drawPreview();
    std::map<int,Tile> tiles;
    std::vector<Shape> overhead,projected;
    std::set<int> selected,stroke;
    QRect extent;
    double zoom=1;
    QPointF pan;
    QWidget* dragging=nullptr;
    QPointF start,last;
    bool panning=false,polygons=false,rectangle=false;
    int hover=-1;
    int brush() const;
    void filterLayers();
    void describe(int);
    void repaintBoth();
    void drawMap();
    void paintMap();
    void cancel();
    void commit(const std::set<int>&);
    std::set<int> connected(int) const;
    void selectTiles(const std::set<int>&,Qt::KeyboardModifiers);
    int hit(QWidget*,QPointF) const;
    void extend(QWidget*,QPointF);
    bool eventFilter(QObject*,QEvent*) override;
public:
    bool editingTiles() const {return dragging!=nullptr;}
    std::function<void(const std::vector<GridLayer>&)> insert;
    GridEditor(Viewport*,const Document&);
    void activate(bool);
    void sync(const std::vector<int>&);
    void drawViewport(const QMatrix4x4&);
};
