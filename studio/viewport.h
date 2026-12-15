#pragma once
#include "renderer.h"
#include "playback.h"
#include "entity_tools.h"
#include "path_points.h"
#include "camera_navigation.h"
#include <set>
#include <QOpenGLWidget>
#include <QTimer>
#include <functional>
#include <QMatrix4x4>
#include <QRubberBand>
#include <optional>

class Viewport : public QOpenGLWidget {
    friend class CameraNavigation;
    CameraNavigation navigation{*this};
    entities::Bounds focusBounds(int targetIndex) const;
    Geometry geometry;
    Frame editFrame, frame;
    std::map<int,std::vector<Vec>> routes;
    std::map<int,VolumeFrame> volumeFrames;
    std::vector<std::pair<int,std::string>> visibleSegments;
    bool selectSegments(const Document&,const std::vector<int>&);
    PathPoints pathPoints;
    void paintPathPoints();
    void pickPathPoints(QPoint,Qt::KeyboardModifiers,QRect);
    QRect pathMarker(const PathPoints::Point&) const;
    RoutePreview routePreview;
    void previewSegments();
    void resetSegments();
    const std::vector<Vec>& routeLine(int id) const {
        auto line=routePreview.lines.find(id);
        return line==routePreview.lines.end()?routes.at(id):line->second;
    }
    std::vector<std::vector<Vec>> outlines;
    void drawRoute();
    fs::path base;
    std::unique_ptr<ModelLibrary> models;
    std::unique_ptr<Scene> editor;
    std::unique_ptr<Materials> materials;
    std::unique_ptr<Playback> simulation;
    QTimer backgroundTick;
    bool wireframe=false;
    bool texturedPreview=false;
    QMatrix4x4 transform;
    handles::Rig rig;
    handles::Drag drag;
    entities::Objects objects;
    entities::Objects zoneParts;
    bool selectZones(const Document&,const std::vector<int>&);
    entities::Bounds zoneBounds(bool draw) const;
    std::set<int> zoneHits(QRect) const;
    entities::Objects speakers;
    void collectSpeakers(const Document&);
    QRect speakerRect(int,const Object&) const;
    QRect markerRect(int,QVector3D,QSize) const;
    void paintSpeakers();
    size_t drawRanges();
    struct LocalPoint {
        std::vector<QVector3D> positions;
        QMatrix4x4 inverse;
    };
    std::string pointField;
    std::map<int,LocalPoint> points;
    bool selectLocalPoints(const Document&,const std::vector<int>&);
    QRect pointRect(int,QVector3D) const;
    void paintLocalPoints();
    std::set<int> pointHits(QPoint,QRect) const;
    entities::Objects pointEdits() const;
    void previewPoint(bool cancel);
    entities::Bounds bounds;
    entities::Drag entityDrag;
    QMatrix4x4 owner,volumeWorld;
    QVector3D routeOffset;
    void drawObjects(const QMatrix4x4& view);
    void pickObjects(QPoint,Qt::KeyboardModifiers,QRect);
    std::set<int> visibleObjects(QRect);
    void finishDrag(bool cancel);
    handles::Snap handleSnap(Qt::KeyboardModifiers) const;
    QRubberBand marquee{QRubberBand::Rectangle,this};
    std::optional<QPoint> anchor;
    void cancelBox() {anchor.reset();marquee.hide();}
    void pick(QPoint,Qt::KeyboardModifiers,QRect box={});
    void overlay();
    QPoint last;
    void release();
    void fail(const std::exception&);
public:
    const Scene* currentScene() const { return simulation?&simulation->currentScene():editor.get(); }
    void previewRendering(RenderOptions options);
    class GridEditor* gridEditor=nullptr;
    explicit Viewport(QWidget* parent);
    ~Viewport() override;
    std::function<void(const std::exception&)> error;
    void load(const Document&,const fs::path&);
    void refresh(const Document&);
    void reloadMaterials() {release();update();}
    const Model& modelFor(const Object&);
    QString chooseModel(const QString& current={});
    void selectRoute(const Document&,int);
    void setRoute(Object&,int,const std::string&) const;
    Vec routeEnd(int id) const {return routes.at(id).back();}
    void selectSurfaces(const Document&,const std::vector<int>&);
    void focusRoute(int targetIndex=-1);
    void play(const Document&);
    void pause(bool paused);
    void stop();
    Tool tool=Tool::None;
    Operation operation=Operation::Select;
    handles::Snap gridSnap;
    Selection selection;
    std::function<void()> inspect;
    std::function<void()> commit;
    std::function<void()> dragging;
    std::function<void(const std::set<int>&,Qt::KeyboardModifiers)> picked;
    std::function<void(entities::Objects)> changed;
    void selectObjects(const Document&,const std::vector<int>&);
    std::vector<std::string> localFields(const Document&,const std::vector<int>&) const;
    void beginLocalPoints(const Document&,const std::vector<int>&,const std::string&);
    void beginPathPoints();
    void endLocalPoints();
    std::function<void(QString,QString)> previewCoordinate;
    int objectAt(QPoint);
    std::function<void(bool)> cameraChanged;
    Camera camera() const {return frame.camera;}
    void setCamera(Camera view) {navigation.cancel();frame.camera=view; update();}
    void cameraCommand(unsigned id);
    void aimCamera(float dx,float dy);
    bool hasSelection() const { return !selection.elements.empty(); }
    Geometry& mesh() {return geometry;}
    void clearSelection() {
        cancelBox();
        drag.finish(geometry,selection,true);
        entityDrag.finish(frame,editFrame,objects,true,zoneParts,owner);
        resetSegments();
        selection={};
        update();
    }
    void setWireframe(bool value) {clearSelection();endLocalPoints();wireframe=value;}
    void previewTextures(bool enabled) {texturedPreview=enabled; update();}
    void seekTextures(int tick);
    size_t faceCount() const {return geometry.faces.size();}
protected:
    void initializeGL() override;
    void paintGL() override;
    bool event(QEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
};
