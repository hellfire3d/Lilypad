#include "viewport.h"
#include "icons.h"
#include <QPainter>
#include <cmath>
#include <numbers>

void Viewport::collectSpeakers(const Document& doc) {
    speakers.clear();
    for (int i=0;i<int(doc.objects.size());++i) {
        const auto& obj=doc.objects[i];
        if (obj.type=="Sound" && obj.properties.contains("Position")) speakers.emplace(i,obj);
    }
}

QRect Viewport::speakerRect(int index,const Object& sound) const {
    return markerRect(index,entities::field(sound,"Position"),objectIcon("Sound").actualSize({16,16}));
}

QRect Viewport::markerRect(int index,QVector3D p,QSize size) const {
    if (entityDrag.active() && objects.contains(index)) p=entityDrag.transform().map(p);
    auto clip=transform*QVector4D(p,1);
    if (clip.w()<=0 || std::abs(clip.z())>clip.w()) return {};
    auto screen=clip.toVector3DAffine();
    QPoint center(qRound((1+screen.x())*width()/2),qRound((1-screen.y())*height()/2));
    return {center-QPoint(size.width()/2,size.height()/2),size};
}

void Viewport::paintSpeakers() {
    auto icon=objectIcon("Sound");
    QPainter painter(this);
    for (const auto& [i,obj]:speakers) {
        auto rect=speakerRect(i,obj);
        if (rect.isEmpty()) continue;
        if (objects.contains(i)) painter.fillRect(rect,palette().highlight());
        icon.paint(&painter,rect);
    }
}

size_t Viewport::drawRanges() {
    size_t count=0;
    auto color=palette().color(QPalette::Highlight);
    for (const auto& [i,obj]:objects) if (speakers.contains(i)) {
        ++count;
        auto p=entities::field(obj,"Position");
        QMatrix4x4 world;
        if (entityDrag.active()) world=entityDrag.transform();
        world.translate(p);
        glPushMatrix();
        glMultMatrixf(world.constData());
        for (auto key:{"MinRadius","MaxRadius"}) {
            float radius=entities::field(obj,key).x();
            if (radius<=0) continue;
            QVector3D extent(radius,radius,radius);
            bounds.include(world.map(-extent));
            bounds.include(world.map(extent));
            glColor3f(color.redF(),color.greenF(),color.blueF());
            for (int plane=0;plane<3;++plane) {
                glBegin(GL_LINE_LOOP);
                for (int n=0;n<96;++n) {
                    auto angle=n*std::numbers::pi_v<float>/48;
                    QVector3D v;
                    v[plane]=radius*std::cos(angle);
                    v[(plane+1)%3]=radius*std::sin(angle);
                    glVertex3f(v.x(),v.y(),v.z());
                }
                glEnd();
            }
        }
        bounds.include(world.map(QVector3D()));
        glPopMatrix();
    }
    return count;
}
