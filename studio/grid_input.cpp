#include "grid_editor.h"
#include "viewport.h"
#include <QTreeWidget>
#include <QAction>
#include <QSpinBox>
#include <QApplication>
#include <QMouseEvent>
#include <QKeyEvent>
#include <cmath>

int GridEditor::hit(QWidget* target,QPointF point) const {
    auto& shapes=target==map?overhead:projected;
    for (auto i=shapes.rbegin();i!=shapes.rend();++i)
        if (i->polygon.containsPoint(point,Qt::OddEvenFill)) return i->index;
    return -1;
}

void GridEditor::cancel() {
    dragging=nullptr;
    panning=false;
    rectangle=false;
    stroke.clear();
    pending.clear();
    firstCell.reset();
    lastCell.reset();
    cursorCell.reset();
    hover=-1;
    repaintBoth();
}

void GridEditor::selectTiles(const std::set<int>& hits,Qt::KeyboardModifiers mods) {
    if (std::any_of(selected.begin(),selected.end(),[&](int i){return !tiles.contains(i);}))
        mods={};
    view->picked(hits,mods);
}

// Flood in authored tile space, even when the linked vertices have moved.
// A masked layer, empty stack or diagonal contact stops the fill.
std::set<int> GridEditor::connected(int seed) const {
    std::map<std::pair<int,int>,int> matching;
    int type=category(tiles.at(seed).flags);
    for (auto& [index,t]:tiles)
        if (category(t.flags)==type) matching.emplace(std::pair{t.x,t.z},index);
    std::vector<int> pending{seed};
    std::set<int> result{seed};
    while (!pending.empty()) {
        const auto& tile=tiles.at(pending.back());
        pending.pop_back();
        for (auto delta:{QPoint(1,0),QPoint(-1,0),QPoint(0,1),QPoint(0,-1)}) {
            auto it=matching.find({tile.x+delta.x(),tile.z+delta.y()});
            if (it!=matching.end() && result.insert(it->second).second) pending.push_back(it->second);
        }
    }
    return result;
}

void GridEditor::extend(QWidget* target,QPointF point) {
    if (panning) pan+=point-last;
    else if (draw->isChecked()) drawAt(target,point,true);
    else if (rectangle) {
        stroke.clear();
        auto box=QRectF(start,point).normalized();
        for (auto& s:target==map?overhead:projected)
            if (box.contains(s.polygon.boundingRect().center())) stroke.insert(s.index);
        auto first=hit(target,start),end=hit(target,point);
        if (first>=0) stroke.insert(first);
        if (end>=0) stroke.insert(end);
    }
    else if (paint->isChecked()) {
        QPointF delta=point-last;
        int steps=std::max(1,int(std::ceil(std::hypot(delta.x(),delta.y()))));
        for (int i=1;i<=steps;i++) {
            int index=hit(target,last+delta*(double(i)/steps));
            if (index>=0) stroke.insert(index);
        }
    }
    last=point;
    repaintBoth();
}

bool GridEditor::eventFilter(QObject* watched,QEvent* event) {
    auto target=static_cast<QWidget*>(watched);
    if (target==map && event->type()==QEvent::Paint) {
        drawMap();
        return true;
    }
    if (target==map && event->type()==QEvent::Wheel) {
        auto wheel=static_cast<QWheelEvent*>(event);
        auto offset=wheel->position()-QRectF(map->rect()).center();
        double next=std::clamp(zoom*std::pow(1.2,wheel->angleDelta().y()/120.),1.,32.);
        pan=next==1 && !draw->isChecked()?QPointF():offset-(offset-pan)*(next/zoom);
        zoom=next;
        map->update();
        return true;
    }
    if (event->type()==QEvent::WindowDeactivate || event->type()==QEvent::FocusOut) {
        if (dragging==target) cancel();
    }
    if ((event->type()==QEvent::ShortcutOverride || event->type()==QEvent::KeyPress) &&
        static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
        event->accept();
        if (event->type()==QEvent::ShortcutOverride) return true;
        cancel();
        select->setChecked(true);
        return true;
    }
    if (event->type()==QEvent::Leave && !dragging) {
        cursorCell.reset();
        describe(-1);
        repaintBoth();
    }
    if (event->type()!=QEvent::MouseMove && event->type()!=QEvent::MouseButtonPress &&
        event->type()!=QEvent::MouseButtonRelease && event->type()!=QEvent::MouseButtonDblClick) return false;
    auto mouse=static_cast<QMouseEvent*>(event);
    auto point=mouse->position();
    int index=hit(target,point);
    if (index!=hover) {
        describe(index);
        repaintBoth();
    }
    if (event->type()==QEvent::MouseMove) {
        if (draw->isChecked() && !dragging) drawAt(target,point,false);
        if (dragging!=target) return false;
        extend(target,point);
        return true;
    }
    bool panMap=target==map && mouse->button()==Qt::MiddleButton;
    if (!panMap && mouse->button()!=Qt::LeftButton) return false;
    if (event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonDblClick) {
        target->setFocus();
        if (event->type()==QEvent::MouseButtonDblClick && select->isChecked() && index>=0) {
            selectTiles({index},{});
            view->focusRoute();
            return true;
        }
        if (!panMap && (sample->isChecked() || (mouse->modifiers()&Qt::AltModifier))) {
            if (index>=0) {
                legend->setCurrentItem(legend->topLevelItem(category(tiles.at(index).flags)));
                if (draw->isChecked()) heightBox->setValue(int(tiles.at(index).height));
                else paint->setChecked(true);
            }
            return true;
        }
        dragging=target;
        panning=panMap;
        rectangle=!panning && (paint->isChecked() || draw->isChecked()) && mouse->modifiers().testFlag(Qt::ShiftModifier);
        start=last=point;
        if (!panMap && fill->isChecked() && index>=0) stroke=connected(index);
        extend(target,point);
        return true;
    }
    if (target!=dragging || panMap!=panning) return true;
    extend(target,point);
    if (panning) {cancel();return true;}
    if (draw->isChecked()) {finishDraw();return true;}
    bool painting=paint->isChecked() || fill->isChecked();
    auto hits=std::move(stroke);
    if (!painting) {
        if ((point-start).manhattanLength()>=QApplication::startDragDistance()) {
            auto box=QRectF(start,point).normalized();
            for (auto& s:target==map?overhead:projected)
                if (box.contains(s.polygon.boundingRect().center())) hits.insert(s.index);
        } else if (index>=0) hits.insert(index);
    }
    cancel();
    if (painting) commit(hits);
    else selectTiles(hits,mouse->modifiers());
    return true;
}
