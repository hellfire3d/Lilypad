#include "handles.h"
#include "StudioQuadric.h"
#include <QQuaternion>
#include <windows.h>
#include <GL/gl.h>
#include <cmath>
#include <algorithm>

namespace handles {
namespace {
// AppDraw/AdornRbxGfx.cpp ray() and sphere(), using OpenRBX's Quadric.cpp.
ManualObject buildArrow() {
    ManualObject mesh;
    Quadric q;
    q.cylinder(nullptr,{},&mesh,.05f,.05f,1.f,12,1);
    q.setOffset({0,0,1});
    q.cylinder(nullptr,{},&mesh,.15f,0,.3f,12,1);
    q.orientation=1;
    q.disk(nullptr,{},&mesh,0,.15f,12,1);
    q.setOffset({0,0,0});
    q.disk(nullptr,{},&mesh,0,.05f,12,1);
    return mesh;
}
ManualObject buildSphere() {
    ManualObject mesh;
    Quadric q;
    q.sphere(nullptr,{},&mesh,1,17,17);
    return mesh;
}
void emitMesh(const ManualObject& mesh) {
    for (const Section& section:mesh.sections) {
        glBegin(section.mode==OT_TRIANGLE_FAN?GL_TRIANGLE_FAN:GL_TRIANGLES);
        for (auto i:section.indices) {
            const auto& v=section.vertices[i];
            glNormal3f(v.normal.x,v.normal.y,v.normal.z);
            glVertex3f(v.position.x,v.position.y,v.position.z);
        }
        glEnd();
    }
}

void light(GLenum id,QVector3D position,QVector3D color,bool specular=false) {
    GLfloat p[]={position.x(),position.y(),position.z(),1};
    GLfloat c[]={color.x(),color.y(),color.z(),1};
    GLfloat black[]={0,0,0,1};
    glEnable(id);
    glLightfv(id,GL_POSITION,p);
    glLightfv(id,GL_DIFFUSE,c);
    glLightfv(id,GL_SPECULAR,specular?c:black);
    glLightfv(id,GL_AMBIENT,black);
}

// Lighting.cpp defaults and RenderLibNew/RenderScene.cpp light placement.
// Convert OpenRBX's up and back axes to the scene's down and forward axes.
void illuminate(const Geometry& geometry,bool arrow) {
    QVector3D lo, hi;
    for (size_t i=0;i<geometry.vertices.size();++i) {
        auto p=geometry.vertices[i];
        QVector3D v(p.x,p.y,p.z);
        if (!i) lo=hi=v;
        for (int k=0;k<3;k++) {lo[k]=std::min(lo[k],v[k]);hi[k]=std::max(hi[k],v[k]);}
    }
    auto box=hi-lo;
    QVector3D center=(hi+lo)*.5f;
    center.setY(hi.y());
    float radius=std::max({box.x(),box.y(),box.z()})*1.717f*.5f*1.3f;
    constexpr float pi=std::numbers::pi_v<float>;
    constexpr float day=14.f/24, hour=2*pi*day;
    float tilt=(-23.5f*std::cos(pi*(day-182.6282f)/182.6282f)-41.7333f)*pi/180;
    QVector3D sun(std::sin(hour)*std::cos(tilt),std::cos(hour)*std::cos(tilt),std::sin(tilt));
    const auto top=QVector3D(209,208,217)/255;
    const auto bottom=QVector3D(122,134,120)/255;
    const auto average=(top+bottom)*.5f;
    GLfloat ambient[]={average.x(),average.y(),average.z(),1};
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glDisable(GL_COLOR_MATERIAL);
    glShadeModel(GL_SMOOTH);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);
    light(GL_LIGHT0,center+sun*radius,QVector3D(152,137,102)*(.9f/255),true);
    light(GL_LIGHT1,center-sun*radius,bottom-average);
    light(GL_LIGHT2,center-QVector3D(0,radius,0),top-average);
    // DrawAdorn::resizeColor and Color3::orange. AdornRbxGfx scales spheres by .8.
    // The pass is opaque. Keep alpha at one for Qt's premultiplied framebuffer.
    const GLfloat orange[]={1,.5f,0,1},blue[]={.8f*.1f,.8f*.6f,.8f,1};
    glMaterialfv(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE,arrow?orange:blue);
    glMaterialfv(GL_FRONT_AND_BACK,GL_SPECULAR,arrow?orange:blue);
    glMaterialf(GL_FRONT_AND_BACK,GL_SHININESS,10);
}
}

Rig layout(const Geometry& mesh,const Selection& selection,QVector3D eye) {
    QVector3D lo,hi;
    for (size_t i=0;i<selection.ids.size();i++) {
        auto v=mesh.vertices[selection.ids[i]];
        QVector3D p(v.x,v.y,v.z);
        if (!i) lo=hi=p;
        for (int j=0;j<3;j++) {lo[j]=std::min(lo[j],p[j]);hi[j]=std::max(hi[j],p[j]);}
    }
    return layout(lo,hi,eye);
}

Rig layout(QVector3D lo,QVector3D hi,QVector3D eye,const QMatrix4x4& world) {
    Rig rig;
    for (int i=0;i<6;i++) {
        auto& h=rig[i];
        int k=i%3;
        h.axis[k]=i<3?-1:1;
        h.base=(hi+lo)*.5f;
        h.base[k]=i<3?lo[k]:hi[k];
        h.base=world.map(h.base);
        h.axis=world.mapVector(h.axis).normalized();
        h.center=h.base+h.axis*(3*stud);
        float distance=eye.distanceToPoint(h.center)/stud;
        h.radius=stud*(distance>28.66242f?distance*.017444445f:.5f);
    }
    return rig;
}

void draw(const Rig& rig,Operation op,const Geometry& mesh) {
    if (op==Operation::Select) return;
    static const auto arrow=buildArrow(),sphere=buildSphere();
    bool move=op==Operation::Move;
    glPushAttrib(GL_ENABLE_BIT|GL_LIGHTING_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    illuminate(mesh,move);
    for (const auto& h:rig) {
        if (h.radius<=0) continue;
        QMatrix4x4 model;
        if (move) {
            constexpr float length=3.5f*stud/1.3f;
            model.translate(h.base);
            model.rotate(QQuaternion::rotationTo({0,0,1},h.axis));
            model.scale(length*.5f,length*.5f,length);
        } else {
            model.translate(h.center);
            model.scale(h.radius);
        }
        glPushMatrix();
        glMultMatrixf(model.constData());
        emitMesh(move?arrow:sphere);
        glPopMatrix();
    }
    glPopAttrib();
}
}
