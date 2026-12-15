#include "decimal.h"
#include "studio.h"
#include "camera_parent.h"
#include <QDockWidget>
#include "viewport.h"
#include "inspector.h"
#include "TreeWidget.h"
#include <QAction>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QVector3D>
#include <QtMath>
#include <algorithm>
#include <sstream>

namespace {
using Point=QVector3D;
Point point(Vec v) { return {v.x,v.y,v.z}; }
Vec vec(Point p) { return {p.x(),p.y(),p.z()}; }
std::string number(float v) { return decimal::number(v); }
std::string text(Point p) {
    return number(p.x())+" "+number(p.y())+" "+number(p.z());
}
Point vectorProperty(const Object& obj,const char* key) {
    std::istringstream field(obj.properties.at(key));
    float x,y,z;
    if (!(field>>x>>y>>z) || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        throw std::runtime_error("Expected three coordinates.");
    return {x,y,z};
}
float scalar(const Object& obj,const char* key) {
    bool ok;
    float v=QString::fromStdString(obj.properties.at(key)).toFloat(&ok);
    if (!ok || !std::isfinite(v)) throw std::runtime_error("Enter a finite number.");
    return v;
}
int integer(const Object& obj,const char* key,int min,int max) {
    bool ok;
    int i=QString::fromStdString(obj.properties.at(key)).toInt(&ok);
    if (!ok || i<min || i>max)
        throw std::runtime_error(std::string(key)+" must be between "+std::to_string(min)+" and "+std::to_string(max)+".");
    return i;
}
Point turn(Point p,int quarters) {
    for (int i=0;i<(quarters+4)%4;++i) p={p.z(),p.y(),-p.x()};
    return p;
}
// The viewport stores the look target. A zone camera stores the eye in
// the player's frame, before the heading is applied (CAMERA.C).
Point sight(const Camera& c) {
    auto y=qDegreesToRadians(c.yaw), p=qDegreesToRadians(c.pitch);
    return Point(std::sin(y)*std::cos(p),std::sin(p),std::cos(y)*std::cos(p))*c.distance;
}
Point origin(const Document& doc,const Object& shot) {
    for (const auto& zone:doc.objects) {
        if (zone.id!=shot.parent) continue;
        if (zone.type=="SpawnLocation") return vectorProperty(zone,"Position");
        if (zone.type!="CameraZone") continue;
        auto p=vectorProperty(zone,"PreviewOrigin");
        if (integer(zone,"Flags",0,65535)&8) p.setY(0);
        return p;
    }
    throw std::runtime_error("Place the camera under a CameraZone or SpawnLocation.");
}
void storeView(Object& shot,const Camera& view,Point anchor,int heading) {
    auto& fields=shot.properties;
    fields["Position"]=text(turn(point(view.position)-sight(view)-anchor,-heading));
    fields["Distance"]=number(view.distance);
    fields["Pitch"]=number(view.pitch);
    fields["Yaw"]=number(view.yaw-90*heading);
}
}

void Viewport::aimCamera(float dx,float dy) {
    auto& c=frame.camera;
    auto eye=point(c.position)-sight(c);
    c.pitch=std::clamp(c.pitch+dy,-90.f,90.f);
    c.yaw+=dx;
    c.position=vec(eye+sight(c));
}

void Studio::validateCamera(const Object& obj) const {
    if (obj.type=="CameraZone" || obj.type=="CameraRegion") {
        auto lo=vectorProperty(obj,"Minimum"),hi=vectorProperty(obj,"Maximum");
        if (lo.x()>hi.x() || lo.z()>hi.z())
            throw std::runtime_error("Minimum must be within Maximum on X and Z.");
        if (obj.type=="CameraZone") {
            integer(obj,"Flags",0,65535);
            integer(obj,"Direction",-1,3);
            vectorProperty(obj,"PreviewOrigin");
        }
    } else if (obj.type=="Camera" && obj.properties.count("Heading")) {
        int h=integer(obj,"Heading",0,3);
        if (zoneShot(doc,obj)) for (const auto& other:doc.objects)
            if (other.id!=obj.id && other.parent==obj.parent && other.type=="Camera" &&
                integer(other,"Heading",0,3)==h)
                throw std::runtime_error("Another camera already uses this heading.");
        if (scalar(obj,"Distance")<0 || std::abs(scalar(obj,"Pitch"))>90)
            throw std::runtime_error("Distance must be nonnegative and pitch between -90 and 90 degrees.");
        scalar(obj,"Yaw");
        vectorProperty(obj,"Position");
    }
}

void Studio::insertZone(int workspace,int next) {
    if (stopAction->isEnabled()) endPlay();
    const auto view=viewport->camera();
    const auto p=point(view.position);
    const Point lo(std::floor(p.x()/256)*256,0,std::floor(p.z()/256)*256);
    Object zone{next,workspace,"CameraZone","CameraZone"};
    zone.properties={{"Enabled","true"},{"Minimum",text(lo)},{"Maximum",text(lo+Point(255,0,255))},
                     {"Flags","0"},{"Direction","-1"},{"PreviewOrigin",text(p)}};
    Object shot{next+1,next,"Camera","Camera"};
    shot.properties["Heading"]="0";
    storeView(shot,view,p,0);
    const auto original=doc.objects.size();
    doc.objects.push_back(std::move(zone));
    doc.objects.push_back(std::move(shot));
    try { viewport->refresh(doc); }
    catch (const std::exception& ex) {
        doc.objects.resize(original);
        statusBar()->showMessage(QString::fromUtf8(ex.what()));
        return;
    }
    rememberInsertion(original);
    rebuildTree(int(original+1));
    auto item=explorer->currentItem();
    item->parent()->setExpanded(true);
    explorer->scrollToItem(item);
}

const Object* Studio::selectedCameraParent() const {
    if (selection.size()!=1) return nullptr;
    return cameraParent(doc,doc.objects.at(selection.front()));
}

bool Studio::prepareCameraChild(Object& child) {
    const auto* zone=selectedCameraParent();
    if (!zone || stopAction->isEnabled()) return false;
    child.parent=zone->id;
    if (zone->type=="SpawnLocation") {
        if (child.type!="Camera") return false;
        child.properties["Heading"]="0";
        storeView(child,viewport->camera(),origin(doc,child),0);
        return true;
    }
    if (child.type=="CameraRegion") {
        // Adding a region must not extend the union of existing regions.
        const auto* bounds=zone;
        for (const auto& part:doc.objects) {
            if (part.parent!=zone->id || part.type!="CameraRegion") continue;
            if (bounds==zone || part.id==doc.objects[selection.front()].id) bounds=&part;
        }
        for (auto key:{"Minimum","Maximum"}) child.properties[key]=bounds->properties.at(key);
        int n=0;
        do { child.name="Region "+std::to_string(++n); }
        while (std::any_of(doc.objects.begin(),doc.objects.end(),[&](const Object& part) {
            return part.parent==zone->id && part.name==child.name;
        }));
        return true;
    }
    const Object* shots[4]={};
    for (const auto& shot:doc.objects)
        if (shot.parent==zone->id && shot.type=="Camera")
            shots[integer(shot,"Heading",0,3)]=&shot;
    int heading=0;
    while (heading<4 && shots[heading]) ++heading;
    if (heading==4) return false;
    static constexpr const char* names[]={"Camera","East","South","West"};
    child.name=names[heading];
    child.properties["Heading"]=std::to_string(heading);
    // CameraController falls back to north before applying the heading.
    if (shots[0] && scalar(*shots[0],"Distance")>0) {
        for (auto key:{"Position","Distance","Pitch","Yaw"})
            child.properties[key]=shots[0]->properties.at(key);
    } else storeView(child,viewport->camera(),origin(doc,child),heading);
    return true;
}

void Studio::syncCamera() {
    const auto& shot=doc.objects.at(editingCamera);
    auto heading=integer(shot,"Heading",0,3);
    Camera view{{},scalar(shot,"Distance"),scalar(shot,"Pitch"),scalar(shot,"Yaw")+90*heading};
    if (view.distance<=0) throw std::runtime_error("This direction is unused. Set a positive Distance to edit it.");
    auto eye=origin(doc,shot)+turn(vectorProperty(shot,"Position"),heading);
    view.position=vec(eye+sight(view));
    viewport->setCamera(view);
}

void Studio::toggleCamera() {
    properties->commitEdit();
    if (editingCamera>=0) {leaveCamera(); return;}
    if (selected<0 || !cameraAction->isEnabled()) return;
    if (stopAction->isEnabled()) endPlay();
    tabs->setCurrentWidget(viewport);
    if (gridDock) gridDock->hide();
    wireAction->setChecked(false);
    savedView=viewport->camera();
    editingCamera=selected;
    try { syncCamera(); }
    catch (const std::exception& ex) {
        editingCamera=-1;
        statusBar()->showMessage(QString::fromUtf8(ex.what()));
        return;
    }
    viewport->cameraChanged=[this](bool done){cameraChanged(done);};
    cameraBar->setEnabled(false);
    leaveCameraAction->setEnabled(true);
    viewport->setFocus();
    statusBar()->showMessage("Editing Camera    Right-drag to aim    Middle-drag to pan    Shift+middle for height    Wheel to dolly    Esc to return");
}

void Studio::cameraChanged(bool finished) {
    if (finished) {finishCameraEdit();inspect(editingCamera);return;}
    auto& shot=doc.objects.at(editingCamera);
    if (!cameraBefore) cameraBefore=shot;
    storeView(shot,viewport->camera(),origin(doc,shot),integer(shot,"Heading",0,3));
    if (!isWindowModified()) {setWindowModified(true); updateTitle();}
}

void Studio::finishCameraEdit() {
    if (!cameraBefore) return;
    rememberProperties({editingCamera},{*cameraBefore});
    cameraBefore.reset();
}

void Studio::leaveCamera() {
    if (editingCamera<0) return;
    finishCameraEdit();
    editingCamera=-1;
    viewport->cameraChanged={};
    cameraBar->setEnabled(true);
    viewport->setCamera(savedView);
    leaveCameraAction->setEnabled(false);
    statusBar()->showMessage("Ready");
}
