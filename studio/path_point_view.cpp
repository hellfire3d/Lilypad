#include "viewport.h"
#include "icons.h"
#include <QPainter>

void Viewport::beginPathPoints() {
    clearSelection();
    pathPoints.load(objects);
    bounds={};
    focusRoute();
    setFocus();
    update();
}

QRect Viewport::pathMarker(const PathPoints::Point& p) const {
    static const auto size=silk("vector").actualSize({16,16});
    return markerRect(-1,pathPoints.position(p),size);
}

void Viewport::paintPathPoints() {
    QPainter painter(this);
    static const auto icon=silk("vector");
    painter.setPen(QPen(palette().highlight(),1,Qt::DashLine));
    QRect previous;
    for (const auto& p:pathPoints.handles) {
        auto r=pathMarker(p);
        if (p.role!=PathPoints::Start && objects.at(p.index).type!="LineSegment" &&
            !previous.isEmpty() && !r.isEmpty())
            painter.drawLine(previous.center(),r.center());
        previous=r;
    }
    for (bool selected:{false,true}) for (const auto& p:pathPoints.handles) {
        if (p.selected!=selected) continue;
        auto r=pathMarker(p);
        if (!r.intersects(rect())) continue;
        painter.fillRect(r,selected?palette().highlight():palette().base());
        painter.setPen(selected?palette().highlightedText().color():palette().mid().color());
        painter.drawRect(r.adjusted(0,0,-1,-1));
        icon.paint(&painter,r);
    }
}

void Viewport::pickPathPoints(QPoint pixel,Qt::KeyboardModifiers mods,QRect box) {
    auto& handles=pathPoints.handles;
    auto endpoint=[](auto role){return role==PathPoints::Start || role==PathPoints::End;};
    std::set<size_t> hits;
    for (size_t i=0;i<handles.size();++i) {
        auto r=pathMarker(handles[i]);
        if (!box.isEmpty()) {
            if (box.intersects(r)) hits.insert(i);
        } else if (r.contains(pixel) && (hits.empty() || handles[*hits.begin()].selected)) {
            hits={i};
        }
    }
    // Endpoints shared by segments of one path act as a single joint.
    if (box.isEmpty() && !hits.empty()) {
        auto& hit=handles[*hits.begin()];
        if (endpoint(hit.role)) for (size_t i=0;i<handles.size();++i) {
            const auto& p=handles[i];
            if (endpoint(p.role) && p.position==hit.position &&
                objects.at(hit.index).parent==objects.at(p.index).parent) hits.insert(i);
        }
    }
    for (size_t i=0;i<handles.size();++i) {
        auto& selected=handles[i].selected;
        if (hits.contains(i)) selected=!(mods&Qt::ControlModifier) || !selected;
        else if (!(mods&(Qt::ControlModifier|Qt::ShiftModifier))) selected=false;
    }
    bounds={};
    update();
}
