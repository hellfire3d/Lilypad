#include "grid_editor.h"
#include "viewport.h"
#include <QAction>
#include <QLabel>
#include <QPainter>

void GridEditor::drawLattice(QPainter& p) {
    auto matrix=mapTransform();
    auto bounds=matrix.inverted().mapRect(QRectF(map->rect())).toAlignedRect();
    p.save();
    p.setTransform(matrix);
    p.setPen(QPen(palette().mid(),0));
    if (matrix.m11()>=4) {
        for (int x=bounds.left();x<=bounds.right();++x) p.drawLine(x,bounds.top(),x,bounds.bottom()+1);
        for (int z=bounds.top();z<=bounds.bottom();++z) p.drawLine(bounds.left(),z,bounds.right()+1,z);
    }
    auto color=surfaces.at(brush()).color;
    color.setAlpha(160);
    p.setBrush(color);
    p.setPen(QPen(palette().highlight(),0));
    for (auto [x,z]:pending) p.drawRect(QRectF(x,-z,1,1));
    if (cursorCell && !occupied.contains(*cursorCell)) {
        p.setPen(QPen(Qt::black,0));
        p.drawRect(QRectF(cursorCell->first,-cursorCell->second,1,1));
    }
    p.restore();
}

void GridEditor::drawPreview() {
    auto color=surfaces.at(brush()).color;
    auto drawCell=[&](GridCell cell) {
        auto layer=placement(cell);
        float x=layer.x*256.f,z=layer.z*256.f;
        std::array<QPointF,4> corners;
        for (int i=0;i<4;++i) {
            auto p=projection*QVector4D(x+256*(i&1),layer.y,z+256*(1-(i>>1)),1);
            if (p.w()<16 || p.w()>view->camera().farPlane) return;
            corners[i]={(1+p.x()/p.w())*view->width()/2,(1-p.y()/p.w())*view->height()/2};
        }
        glColor4ub(color.red(),color.green(),color.blue(),150);
        glBegin(GL_TRIANGLE_STRIP);
        for (auto p:corners) glVertex2d(p.x(),p.y());
        glEnd();
        glColor3ub(255,255,255);
        glLineWidth(1);
        glBegin(GL_LINE_LOOP);
        for (int i:quadLoop) glVertex2d(corners[i].x(),corners[i].y());
        glEnd();
    };
    for (auto cell:pending) drawCell(cell);
    if (cursorCell && !pending.contains(*cursorCell) && !occupied.contains(*cursorCell)) drawCell(*cursorCell);
}

void GridEditor::repaintBoth() {
    map->update();
    view->update();
}

void GridEditor::describe(int i) {
    hover=i;
    if (!tiles.contains(i)) {
        if (draw->isChecked()) {
            details->setText(tr("Drag to draw. Shift fills a rectangle."));
            return;
        }
        details->setText(tiles.empty()?tr("No collision tiles"):tr("Wheel to zoom, middle drag to pan"));
        return;
    }
    auto& t=tiles.at(i);
    details->setText(tr("%1, %2    Y %3    %4/%5    %6").arg(t.x).arg(t.z).arg(t.height)
        .arg(t.layer).arg(t.count).arg(surfaces[category(t.flags)].label));
}

void GridEditor::drawMap() {
    overhead.clear();
    if (!extent.isEmpty()) {
        auto matrix=mapTransform();
        double unit=matrix.m11();
        for (auto& [i,t]:tiles) {
            QRectF r(matrix.map(QPointF(t.x,-t.z)),QSizeF(unit,unit));
            if (r.intersects(map->rect())) overhead.push_back({i,QPolygonF(r),0});
        }
    }
    paintMap();
}

void GridEditor::drawViewport(const QMatrix4x4& transform) {
    projection=transform;
    projected.clear();
    for (auto& [i,t]:tiles) {
        Shape shape{i,{},0};
        for (auto p:t.corners) {
            auto q=transform*QVector4D(p.x,p.y,p.z,1);
            if (q.w()<16 || q.w()>view->camera().farPlane) break;
            shape.depth+=q.w();
            shape.polygon<<QPointF((1+q.x()/q.w())*view->width()/2,(1-q.y()/q.w())*view->height()/2);
        }
        if (shape.polygon.size()!=int(t.corners.size()) || !shape.polygon.boundingRect().intersects(view->rect())) continue;
        shape.depth/=shape.polygon.size();
        projected.push_back(std::move(shape));
    }
    std::stable_sort(projected.begin(),projected.end(),[](auto& a,auto& b){return a.depth>b.depth;});
    map->update();
    // Use the viewport's fixed-function context. Both hit testing and
    // rendering use the projected perimeter, including collision-only faces.
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_LINE_BIT|GL_CURRENT_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    // Qt composites the viewport as premultiplied RGBA. Leave the opaque
    // scene's alpha intact when drawing translucent editor guides.
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0,view->width(),view->height(),0,-1,1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    auto path=[](const QPolygonF& poly,GLenum mode,QColor c,int alpha){
        glColor4ub(c.red(),c.green(),c.blue(),alpha);
        glBegin(mode);
        if (mode==GL_TRIANGLE_STRIP && poly.size()==4) {
            for (int j:quadLoop) glVertex2d(poly[j].x(),poly[j].y());
        } else for (auto p:poly) glVertex2d(p.x(),p.y());
        glEnd();
    };
    for (auto& shape:projected) {
        auto& t=tiles.at(shape.index);
        bool active=stroke.contains(shape.index);
        auto color=surfaces[active?brush():category(t.flags)].color;
        path(shape.polygon,GL_TRIANGLE_STRIP,color,active?190:t.flags&1?84:36);
        path(shape.polygon,GL_LINE_LOOP,color.lighter(125),190);
    }
    for (auto& shape:projected) {
        bool over=shape.index==hover;
        if (!over && !selected.contains(shape.index) && !stroke.contains(shape.index)) continue;
        glLineWidth(4);
        path(shape.polygon,GL_LINE_LOOP,Qt::black,215);
        glLineWidth(2);
        path(shape.polygon,GL_LINE_LOOP,over?Qt::yellow:Qt::white,255);
    }
    if (draw->isChecked()) drawPreview();
    if (dragging==view && (select->isChecked() || (rectangle && !draw->isChecked()))) {
        QPolygonF rect(QRectF(start,last).normalized());
        path(rect,GL_POLYGON,palette().highlight().color(),65);
        path(rect,GL_LINE_LOOP,Qt::white,255);
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

void GridEditor::paintMap() {
    QPainter p(map);
    p.fillRect(map->rect(),palette().window());
    if (draw->isChecked()) drawLattice(p);
    QRectF visible;
    std::set<int> shown;
    for (auto& s:projected) shown.insert(s.index);
    for (auto& shape:overhead) {
        auto& tile=tiles.at(shape.index);
        bool painting=stroke.contains(shape.index);
        auto color=surfaces[painting?brush():category(tile.flags)].color;
        auto bounds=shape.polygon.boundingRect();
        if (shown.contains(shape.index)) visible|=bounds;
        auto corner=bounds.topLeft().toPoint();
        auto size=bounds.bottomRight().toPoint()-corner;
        QRect r(corner,QSize(size.x(),size.y()));
        int gap=bounds.width()>=8?1:0;
        p.fillRect(r.adjusted(0,0,-gap,-gap),color);
        if (tile.count>1 && r.width()>6) {
            int side=r.width()/3;
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::white);
            p.drawPolygon(QPolygon{r.topLeft(),r.topLeft()+QPoint(side,0),r.topLeft()+QPoint(0,side)});
        }
    }
    if (!visible.isEmpty()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::black,3));
        p.drawRect(visible);
        p.setPen(Qt::white);
        p.drawRect(visible);
    }
    for (auto& shape:overhead) {
        bool over=shape.index==hover;
        if (!over && !selected.contains(shape.index) && !stroke.contains(shape.index)) continue;
        auto fill=palette().highlight().color();
        fill.setAlpha(over?105:65);
        p.setBrush(fill);
        p.setPen(QPen(Qt::black,2));
        p.drawPolygon(shape.polygon);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(over?Qt::yellow:Qt::white,1));
        p.drawPolygon(shape.polygon);
    }
    if (dragging==map && !panning && (select->isChecked() || (rectangle && !draw->isChecked()))) {
        QColor color=palette().highlight().color();
        p.setPen(QPen(color,1,Qt::DashLine));
        color.setAlpha(45);
        p.setBrush(color);
        p.drawRect(QRectF(start,last).normalized());
    }
}
