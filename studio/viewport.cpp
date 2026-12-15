#include "viewport.h"
#include "grid_editor.h"
#include "editor_camera.h"
#include "CommandIds.h"
#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QScopedValueRollback>
#include <QWheelEvent>
#include <QToolTip>
#include <algorithm>
#include <cmath>

static fs::path runtime() {
    return fs::path(QCoreApplication::applicationDirPath().toStdWString())/"runtime";
}
static GuiViewport drawableSize(const QWidget& view) {
    const auto size=view.size()*view.devicePixelRatioF();
    return {size.width(),size.height()};
}

Viewport::Viewport(QWidget* parent):QOpenGLWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    // While the viewport is hidden Qt stops painting. Keep scripts running
    // without spinning the render loop in a background tab.
    connect(&backgroundTick,&QTimer::timeout,this,[this] {
        if (isVisible() && !window()->isMinimized()) return;
        try { simulation->advance(); }
        catch (const std::exception& ex) { fail(ex); }
    });
}
Viewport::~Viewport() {
    if (context()) disconnect(context(),nullptr,this,nullptr);
    release();
}
void Viewport::initializeGL() {
    connect(context(),&QOpenGLContext::aboutToBeDestroyed,this,&Viewport::release);
}
void Viewport::previewRendering(RenderOptions options) {
    if (materials) materials->lighting.options=options;
    update();
}
void Viewport::release() {
    if (!materials) return;
    makeCurrent();
    materials.reset();
    doneCurrent();
}
void Viewport::load(const Document& doc,const fs::path& dir) {
    auto parsed=parseGeometry(doc.geometry);
    auto library=std::make_unique<ModelLibrary>(dir);
    auto next=std::make_unique<Scene>(runtime(),doc,false,parsed,*library,drawableSize(*this));
    auto snapshot=next->snapshot();
    routes=next->routes(&volumeFrames);
    visibleSegments.clear();
    stop();
    clearSelection();
    endLocalPoints();
    objects.clear();
    bounds={};
    release();
    geometry=std::move(parsed);
    base=dir;
    editor=std::move(next);
    models=std::move(library);
    frame=editFrame=std::move(snapshot);
    collectSpeakers(doc);
    update();
}
void Viewport::refresh(const Document& doc) {
    auto next=std::make_unique<Scene>(runtime(),doc,false,geometry,*models,drawableSize(*this));
    auto preview=next->snapshot();
    routes=next->routes(&volumeFrames);
    editor=std::move(next);
    if (!simulation) {
        const auto& a=editFrame.camera;
        const auto& b=preview.camera;
        Camera view=frame.camera;
        int textureTick=frame.tick;
        frame=preview;
        if (texturedPreview) editor->previewTextures(frame,textureTick);
        if (a.distance==b.distance && a.pitch==b.pitch && a.yaw==b.yaw &&
            a.position.x==b.position.x && a.position.y==b.position.y && a.position.z==b.position.z)
            frame.camera=view;
        else navigation.cancel();
    }
    editFrame=std::move(preview);
    collectSpeakers(doc);
    update();
}
void Viewport::seekTextures(int tick) {
    if (!editor || simulation) return;
    editor->previewTextures(frame,tick);
    update();
}
void Viewport::play(const Document& doc) {
    navigation.cancel();
    cancelBox();
    finishDrag(true);
    endLocalPoints();
    simulation=std::make_unique<Playback>(runtime(),doc,geometry,*models,drawableSize(*this));
    backgroundTick.start(33);
    setFocus();
    update();
}
void Viewport::stop() {
    navigation.cancel();
    backgroundTick.stop();
    const Camera saved=frame.camera;
    bool wasPlaying=bool(simulation);
    simulation.reset();
    frame=editFrame;
    if (wasPlaying) frame.camera=saved;
    update();
}
void Viewport::pause(bool paused) {
    if (!simulation) return;
    simulation->pause(paused);
    if (paused) backgroundTick.stop();
    else backgroundTick.start(33);
    update();
}
void Viewport::fail(const std::exception& ex) {
    if (simulation) stop();
    if (error) error(ex);
}

void Viewport::paintGL() {
    try {
        const auto size=drawableSize(*this);
        if (simulation) simulation->resizeGui(size);
        else if (editor && editor->resizeGui(size,frame)) editFrame.gui=frame.gui;
        if (!simulation) {
            frame.camera.verticalSlope=cameraChanged?120.f/256:editor_camera::slope;
            frame.camera.farPlane=cameraChanged?65536.f:editor_camera::farPlane;
        }
        const bool moving=!simulation && navigation.advance();
        const auto& sample=simulation?simulation->advance():frame;
        if (moving || (simulation && !simulation->paused()))
            QTimer::singleShot(0,this,[this] { update(); });
        if (!sample.camera.distance) return;
        if (!materials) materials=std::make_unique<Materials>(base,*models);
        const auto [w,h]=size;
        bool volumeSelected=objects.size()==1 && entities::isVolume(objects.begin()->second.type);
        if (gridEditor && !simulation) {
            // Keep the terrain legible away from the player while painting.
            QScopedValueRollback<bool> darkness(frame.darkness,false);
            renderWorld(*materials,geometry,sample,w,h);
        } else if ((wireframe || volumeSelected) && !simulation)
            renderWorld(*materials,geometry,sample,w,h,wireframe && !texturedPreview);
        else ::render(*materials,geometry,sample,w,h);
        if (!simulation) {
            if (gridEditor) {
                float mv[16],pr[16];
                glGetFloatv(GL_MODELVIEW_MATRIX,mv);
                glGetFloatv(GL_PROJECTION_MATRIX,pr);
                transform=QMatrix4x4(pr).transposed()*QMatrix4x4(mv).transposed();
                gridEditor->drawViewport(transform);
                return;
            }
            drawRoute();
            overlay();
            if (!wireframe && !cameraChanged && !speakers.empty()) paintSpeakers();
            if (!wireframe && !cameraChanged && !points.empty()) paintLocalPoints();
            if (!wireframe && !cameraChanged && pathPoints.active()) paintPathPoints();
        }
    } catch (const std::exception& ex) { fail(ex); }
}
bool Viewport::event(QEvent* event) {
    if (event->type()==QEvent::UngrabMouse) navigation.endOrbit();
    if (event->type()==QEvent::FocusOut || event->type()==QEvent::WindowDeactivate ||
        event->type()==QEvent::Hide)
        navigation.cancel();
    if (pathPoints.active() && event->type()==QEvent::ToolTip) {
        auto help=static_cast<QHelpEvent*>(event);
        QStringList labels;
        for (const auto& p:pathPoints.handles) if (pathMarker(p).contains(help->pos())) {
            constexpr const char* names[]={"Start","Control1","Control2","End","Center"};
            labels<<QString::fromStdString(objects.at(p.index).name+" · "+names[p.role]+"  "+
                                           entities::text(pathPoints.position(p)));
        }
        QToolTip::showText(help->globalPos(),labels.join('\n'),this);
        return true;
    }
    if ((!points.empty() || pathPoints.active()) && !entityDrag.active() && !anchor && event->type()==QEvent::KeyPress &&
        static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
        endLocalPoints();
        return true;
    }
    if ((drag.active() || entityDrag.active() || anchor) && (event->type()==QEvent::FocusOut || event->type()==QEvent::WindowDeactivate ||
        (event->type()==QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape))) {
        cancelBox();
        finishDrag(true);
    }
    if (simulation && (event->type()==QEvent::KeyPress || event->type()==QEvent::KeyRelease)) {
        auto* key=static_cast<QKeyEvent*>(event);
        if (key->isAutoRepeat() || (simulation->paused() && event->type()==QEvent::KeyPress)) return true;
        auto name=QKeySequence(key->key()).toString(QKeySequence::PortableText);
        if (key->key()==Qt::Key_Space) name="Space";
        try { simulation->key(name.toUtf8().constData(),event->type()==QEvent::KeyPress); }
        catch (const std::exception& ex) { fail(ex); }
        return true;
    }
    if (!simulation && (event->type()==QEvent::KeyPress || event->type()==QEvent::KeyRelease)) {
        try {
            if (navigation.key(static_cast<QKeyEvent*>(event))) {event->accept();return true;}
        } catch (const std::exception& ex) {fail(ex);return true;}
    }
    return QOpenGLWidget::event(event);
}

void Viewport::cameraCommand(unsigned id) {
    if (simulation || cameraChanged) return;
    setFocus();
    try {navigation.command(id);}
    catch (const std::exception& ex) {fail(ex);}
}

handles::Snap Viewport::handleSnap(Qt::KeyboardModifiers mods) const {
    if (mods.testFlag(Qt::AltModifier)) return {};
    if (drag.active()) return gridSnap;
    // Zones already round to whole tiles. Other objects can have rotated
    // local axes, so quantize travel rather than world coordinates.
    if (!zoneParts.empty()) return {};
    return {gridSnap.step,false};
}

void Viewport::mousePressEvent(QMouseEvent* event) {
    last=event->pos();
    setFocus();
    if (!simulation && !cameraChanged) {
        if (event->button()==Qt::RightButton) {navigation.beginOrbit(event);return;}
        if (event->buttons()&Qt::RightButton) return;
        navigation.cancel();
    }
    if (simulation || cameraChanged || event->button()!=Qt::LeftButton) return;
    bool allowHandle=!(event->modifiers() & ~Qt::AltModifier);
    if (!wireframe) {
        if (allowHandle && entityDrag.begin(rig,transform,size(),last,operation,bounds)) return;
        anchor=last;
    } else if (tool!=Tool::None) {
        if (allowHandle && hasSelection() &&
            drag.begin(rig,transform,size(),last,operation,geometry,selection)) return;
        anchor=last;
    }
}
void Viewport::mouseMoveEvent(QMouseEvent* event) {
    if (simulation) return;
    if (navigation.orbit(event)) return;
    if (anchor) {
        if (!marquee.isHidden() || (event->pos()-*anchor).manhattanLength()>=QApplication::startDragDistance()) {
            marquee.setGeometry(QRect(*anchor,event->pos()).normalized());
            marquee.show();
        }
        return;
    }
    if (entityDrag.active()) {
        entityDrag.move(transform,size(),event->pos(),editFrame,frame,objects,handleSnap(event->modifiers()));
        if (!points.empty()) previewPoint(false);
        if (objects.begin()->second.type.ends_with("Segment")) previewSegments();
        update();
        return;
    }
    if (drag.active()) {
        drag.move(transform,size(),event->pos(),geometry,selection,handleSnap(event->modifiers()));
        if (dragging) dragging();
        update();
        return;
    }
    auto delta=event->pos()-last;
    last=event->pos();
    auto& cam=frame.camera;
    if (event->buttons()&Qt::RightButton) {
        if (!cameraChanged) return;
        aimCamera(delta.x()*.4f,delta.y()*.3f);
    } else if (event->buttons()&Qt::MiddleButton) {
        cam.view.reset();
        float angle=cam.yaw*3.14159265f/180;
        float dx=-delta.x()*cam.distance/height(), dz=delta.y()*cam.distance/height();
        if (cameraChanged && (event->modifiers()&Qt::ShiftModifier)) {
            cam.position.y-=dz;
            dz=0;
        }
        cam.position.x+=std::cos(angle)*dx+std::sin(angle)*dz;
        cam.position.z+=std::cos(angle)*dz-std::sin(angle)*dx;
    } else return;
    if (cameraChanged && !delta.isNull()) cameraChanged(false);
    update();
}
void Viewport::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button()==Qt::RightButton) navigation.endOrbit();
    if (anchor && event->button()==Qt::LeftButton) {
        auto box=marquee.isHidden()?QRect():QRect(*anchor,event->pos()).normalized();
        auto point=*anchor;
        cancelBox();
        if (wireframe) pick(point,event->modifiers(),box);
        else pickObjects(point,event->modifiers(),box);
        return;
    }
    if (cameraChanged && (event->button()==Qt::RightButton || event->button()==Qt::MiddleButton))
        cameraChanged(true);
    if (simulation && event->button()==Qt::LeftButton) {
        try { simulation->click(event->position().x(),event->position().y(),width(),height()); }
        catch (const std::exception& ex) { fail(ex); }
        return;
    }
    if (entityDrag.active() && event->button()==Qt::LeftButton) {
        entityDrag.move(transform,size(),event->pos(),editFrame,frame,objects,handleSnap(event->modifiers()));
        finishDrag(false);
    } else if (drag.active() && event->button()==Qt::LeftButton) {
        drag.move(transform,size(),event->pos(),geometry,selection,handleSnap(event->modifiers()));
        finishDrag(false);
    }
}
void Viewport::finishDrag(bool cancel) {
    if (entityDrag.active()) {
        auto local=!cancel && !points.empty()?pointEdits():entities::Objects{};
        if (!points.empty() && local.empty()) previewPoint(true);
        if (!cancel && objects.begin()->second.type.ends_with("Segment")) {
            previewSegments();
            local=std::move(routePreview.edits);
        }
        resetSegments();
        auto edits=entityDrag.finish(frame,editFrame,objects,cancel,zoneParts,owner);
        if (!local.empty()) edits=std::move(local);
        if (!edits.empty() && changed) changed(std::move(edits));
        update();
        return;
    }
    if (!drag.active()) return;
    if (drag.finish(geometry,selection,cancel) && commit) commit();
    if (inspect) inspect();
    update();
}
void Viewport::wheelEvent(QWheelEvent* event) {
    if (simulation || drag.active() || entityDrag.active() || anchor) return;
    int scroll=event->angleDelta().y();
    if (!scroll) scroll=event->pixelDelta().y();
    if (!scroll) return;
    if (!cameraChanged) {
        navigation.command(scroll>0?ID_CAMERA_ZOOM_IN:ID_CAMERA_ZOOM_OUT);
        event->accept();
        return;
    }
    auto& cam=frame.camera;
    auto distance=std::clamp(cam.distance*(scroll>0?.8f:1.25f),1.f,32000.f);
    if (cam.distance==distance) return;
    cam.distance=distance;
    cameraChanged(false);
    cameraChanged(true);
    update();
}
