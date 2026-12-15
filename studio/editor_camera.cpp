#include "editor_camera.h"
#include "CommandIds.h"
#include <QQuaternion>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace editor_camera {
namespace {
using Point=QVector3D;
constexpr float minDistance=.5f*handles::stud;
constexpr float maxDistance=1000.f*handles::stud;
Point vector(Vec v) {return {v.x,v.y,v.z};}
Vec vec(Point p) {return {p.x(),p.y(),p.z()};}
QQuaternion rotation(const Camera& c) {
    if (c.view) {
        const auto& a=c.view->axes;
        return QQuaternion::fromAxes(vector(a[0])/4096,vector(a[1])/4096,vector(a[2])/4096);
    }
    return QQuaternion::fromEulerAngles(-c.pitch,c.yaw,0);
}
Point eye(const Camera& c) {
    if (c.view) return vector(c.view->eye);
    return vector(c.position)-rotation(c).rotatedVector({0,0,c.distance});
}
void angles(Camera& c,Point direction) {
    float flat=std::hypot(direction.x(),direction.z());
    if (flat>0) c.yaw=qRadiansToDegrees(std::atan2(direction.x(),direction.z()));
    c.pitch=qRadiansToDegrees(std::atan2(direction.y(),flat));
}
}

// Camera::onWrapMouse. Frogger uses positive Y down and positive Z forward.
void orbit(Camera& c,float horizontal,float vertical) {
    c.view.reset();
    if (horizontal) c.yaw=std::remainder(c.yaw+horizontal*.4f,360.f);
    if (vertical) c.pitch=std::clamp(c.pitch+vertical*.3f,-81.f,81.f);
}

void zoom(Camera& c,int direction) {
    c.view.reset();
    if (direction>0) c.distance=std::max(minDistance,c.distance/1.25f);
    if (direction<0) c.distance=std::min(maxDistance,c.distance*1.25f);
}

void command(Camera& c,unsigned id) {
    // The discrete pan commands snap heading to eighth turns. Tilt uses
    // elevation in OpenRBX, which has the opposite sign from our pitch.
    c.view.reset();
    switch(id) {
    case ID_CAMERA_PAN_LEFT:
    case ID_CAMERA_PAN_RIGHT: {
        float step=id==ID_CAMERA_PAN_LEFT?-1.f:1.f;
        float heading=std::remainder(90.f+c.yaw,360.f);
        c.yaw=std::remainder(45.f*std::floor(heading/45.f+step+.5f)-90.f,360.f);
        break;
    }
    case ID_CAMERA_TILT_UP:
    case ID_CAMERA_TILT_DOWN: {
        float step=id==ID_CAMERA_TILT_UP?-1.f:1.f;
        c.pitch=std::clamp(-10.f*(std::floor(-c.pitch/10.f+.5f)+step),-81.f,81.f);
        break;
    }
    case ID_CAMERA_ZOOM_IN: zoom(c,1); break;
    case ID_CAMERA_ZOOM_OUT: zoom(c,-1); break;
    }
}

void fly(Camera& c,Camera* goal,int forward,int right,float seconds) {
    if (!forward && !right) return;
    constexpr float speed=8.f*handles::stud;
    const auto local=Point(float(right),0,float(forward)).normalized()*(speed*seconds);
    const auto offset=rotation(c).rotatedVector(local);
    c.position=vec(vector(c.position)+offset);
    // Move the whole orbit, including any turn or zoom still in progress.
    if (c.view) {
        c.view->eye=vec(vector(c.view->eye)+offset);
        c.view->translation=vec(vector(c.view->translation)-local);
    }
    if (goal) goal->position=vec(vector(goal->position)+offset);
}

void frame(Camera& c,const entities::Bounds& bounds,float aspect,bool lookOnly) {
    if (!bounds.valid) return;
    auto center=(bounds.lo+bounds.hi)*.5f;
    if (lookOnly) {
        auto d=center-eye(c);
        if (d.isNull()) return;
        angles(c,d);
        c.distance=d.length();
    } else {
        // Camera::zoomExtents expands by 0.1 stud, then bisects the
        // distance until the same tolerance is reached.
        float low=minDistance,high=maxDistance;
        float d=std::clamp(c.distance,low,high);
        auto half=(bounds.hi-bounds.lo)*.5f+Point(1,1,1)*(.1f*handles::stud);
        auto inverse=rotation(c).conjugated();
        float required=0;
        for (int i=0;i<8;++i) {
            Point corner(i&1?half.x():-half.x(),i&2?half.y():-half.y(),i&4?half.z():-half.z());
            auto p=inverse.rotatedVector(corner);
            float reach=std::max(std::abs(p.x())/aspect,std::abs(p.y()))/slope;
            required=std::max(required,std::max(16.f,reach)-p.z());
        }
        while (high-low>=.1f*handles::stud) {
            c.distance=d;
            if (d>=required) high=d;
            else low=d;
            d=(low+high)*.5f;
        }
    }
    c.position=vec(center);
    c.view.reset();
}

// Camera::onHeartbeat interpolates the eye and rotation independently.
// Keep full axes during a turn, including the intermediate roll.
bool advance(Camera& current,const Camera& goal,float seconds) {
    auto a=rotation(current), b=rotation(goal);
    auto from=eye(current), to=eye(goal);
    // Match the original 90% response over 1/30 second at any frame rate.
    const float blend=1.f-std::pow(.1f,30.f*seconds);
    auto q=QQuaternion::slerp(a,b,blend).normalized();
    auto p=from+(to-from)*blend;
    if ((to-p).length()<std::max(.01f,to.length()*1e-6f) &&
        std::abs(QQuaternion::dotProduct(q,b))>=1.f-1e-7f) {
        current=goal;
        return false;
    }
    Point x,y,z;
    q.getAxes(&x,&y,&z);
    current.distance+=(goal.distance-current.distance)*blend;
    current.position=vec(p+z*current.distance);
    angles(current,z);
    current.view=CameraView{{vec(x*4096),vec(y*4096),vec(z*4096)},vec(p),
        {-Point::dotProduct(x,p),-Point::dotProduct(y,p),-Point::dotProduct(z,p)}};
    return true;
}
}
