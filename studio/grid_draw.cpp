#include "grid_editor.h"
#include "viewport.h"
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>
#include <cmath>

void GridEditor::setupDraw(QVBoxLayout* column) {
    auto controls=new QWidget;
    auto row=new QHBoxLayout(controls);
    row->setContentsMargins(0,0,0,0);
    heightBox=new QSpinBox;
    heightBox->setRange(-32768,32767);
    heightBox->setPrefix(tr("Y  "));
    heightBox->setToolTip(tr("Height in map units. Positive Y is down. Alt-click a tile to sample its height and surface."));
    heightBox->setKeyboardTracking(false);
    snap=new QCheckBox(tr("Snap to faces"));
    snap->setChecked(true);
    snap->setToolTip(tr("Use the matching face nearest Y. Empty space gets a flat collision tile at Y."));
    row->addWidget(heightBox,1);
    row->addWidget(snap);
    column->addWidget(controls);
    controls->hide();
    connect(draw,&QAction::toggled,this,[this,controls](bool enabled) {
        cancel();
        controls->setVisible(enabled);
        layers->setEnabled(!enabled);
        if (enabled) {
            layers->setCurrentIndex(0);
            drawExtent=extent;
            if (drawExtent.isEmpty()) {
                auto p=view->camera().position;
                drawExtent=QRect(int(std::floor(p.x/256))-4,-int(std::floor(p.z/256))-4,9,9);
            }
            drawExtent.adjust(-2,-2,2,2);
        }
        filterLayers();
    });
    connect(heightBox,&QSpinBox::valueChanged,this,&GridEditor::updateTargets);
    connect(snap,&QCheckBox::toggled,this,&GridEditor::updateTargets);
}

void GridEditor::updateTargets() {
    targets.clear();
    if (snap->isChecked()) targets=gridTargets(view->mesh(),doc,heightBox->value());
    repaintBoth();
}

GridLayer GridEditor::placement(GridCell cell) const {
    auto match=targets.find(cell);
    auto layer=match==targets.end()?GridLayer{cell.first,cell.second,heightBox->value(),-1}:match->second;
    layer.flags=surfaces.at(brush()).bits;
    return layer;
}

QTransform GridEditor::mapTransform() const {
    auto bounds=draw->isChecked()?drawExtent:extent;
    auto unit=zoom*std::min(double(map->width())/(bounds.width()+1),double(map->height())/(bounds.height()+1));
    auto origin=QRectF(map->rect()).center()+pan-QRectF(bounds).center()*unit;
    return QTransform(unit,0,0,unit,origin.x(),origin.y());
}

void GridEditor::drawAt(QWidget* target,QPointF point,bool placing) {
    cursorCell.reset();
    auto locate=[&]() -> std::optional<GridCell> {
        if (!QRectF(target->rect()).contains(point)) return {};
        if (target==map) {
            auto p=mapTransform().inverted().map(point);
            return GridCell{int(std::floor(p.x())),-int(std::floor(p.y()))};
        }
        // A click on a visible tile must not create a tile behind it.
        if (auto index=hit(view,point);index>=0) {
            const auto& tile=tiles.at(index);
            return GridCell{tile.x,tile.z};
        }
        // Unproject onto the chosen height plane, clipping at the same
        // near and far distances as the viewport.
        bool ok;
        auto inv=projection.inverted(&ok);
        if (!ok) return {};
        float x=2*point.x()/target->width()-1,y=1-2*point.y()/target->height();
        auto a=inv.map(QVector3D(x,y,-1)),b=inv.map(QVector3D(x,y,1));
        // Pick snapped footprints at their own heights, just as they
        // appear in the preview. Prefer the nearest visible one.
        if (a.y()==b.y()) return {};
        float closest=1;
        std::optional<GridCell> surface;
        for (const auto& [cell,layer]:targets) {
            if (occupied.contains(cell)) continue;
            float t=(layer.y-a.y())/(b.y()-a.y());
            if (!(t>=0 && t<closest)) continue;
            auto p=a+(b-a)*t;
            if (std::floor(p.x()/256)==cell.first && std::floor(p.z()/256)==cell.second) {
                closest=t;
                surface=cell;
            }
        }
        if (surface) return surface;
        float t=(heightBox->value()-a.y())/(b.y()-a.y());
        if (!(t>=0 && t<=1)) return {};
        auto p=a+(b-a)*t;
        return GridCell{int(std::floor(p.x()/256)),int(std::floor(p.z()/256))};
    };
    cursorCell=locate();
    if (!cursorCell) {lastCell.reset(); repaintBoth(); return;}
    auto [x,z]=*cursorCell;
    auto add=[&](int a,int b) {
        if (!occupied.contains({a,b})) pending.emplace(a,b);
    };
    if (placing) {
        if (!firstCell) firstCell=cursorCell;
        if (rectangle) {
            pending.clear();
            auto [a,b]=*firstCell;
            for (int i=std::min(a,x);i<=std::max(a,x);++i)
                for (int j=std::min(b,z);j<=std::max(b,z);++j) add(i,j);
        } else {
            auto [a,b]=lastCell.value_or(*cursorCell);
            int n=std::max({1,std::abs(x-a),std::abs(z-b)});
            for (int i=0;i<=n;++i)
                add(a+int(std::round(double(x-a)*i/n)),b+int(std::round(double(z-b)*i/n)));
        }
        lastCell=cursorCell;
    }
    auto layer=placement(*cursorCell);
    auto kind=occupied.contains(*cursorCell)?tr("Occupied"):layer.face>=0?tr("Face %1").arg(layer.face):tr("Flat");
    details->setText(tr("%1, %2    Y %3    %4").arg(x).arg(z).arg(layer.y).arg(kind));
    summary->setText(tr("Draw Tiles    %1 new    %2").arg(pending.size()).arg(surfaces[brush()].label));
    repaintBoth();
}

void GridEditor::finishDraw() {
    std::vector<GridLayer> added;
    for (auto cell:pending) added.push_back(placement(cell));
    cancel();
    if (!added.empty() && insert) insert(added);
}
