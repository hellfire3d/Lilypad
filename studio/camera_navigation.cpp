#include "camera_navigation.h"
#include "viewport.h"
#include "grid_editor.h"
#include "editor_camera.h"
#include "CommandIds.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QCursor>
#include <algorithm>

bool CameraNavigation::available() const {
    return !view.simulation && !view.cameraChanged && !view.anchor &&
        !view.drag.active() && !view.entityDrag.active() &&
        !(view.gridEditor && view.gridEditor->editingTiles());
}

void CameraNavigation::cancel() {
    endOrbit();
    elapsed.invalidate();
    keys.clear();
    if (goal) view.frame.camera.view.reset();
    goal.reset();
}

void CameraNavigation::wake() {
    if (!elapsed.isValid()) elapsed.start();
    view.update();
}

Camera& CameraNavigation::target() {
    if (!goal) {
        goal=view.frame.camera;
        goal->view.reset();
    }
    wake();
    return *goal;
}

bool CameraNavigation::advance() {
    if (!elapsed.isValid()) return false;
    if (!available()) {cancel();return false;}
    // Use sub-millisecond frame times, but don't catch up after a long UI stall.
    const float seconds=std::min(elapsed.nsecsElapsed()/1000000000.f,.1f);
    elapsed.start();
    auto& camera=view.frame.camera;
    if (goal && !editor_camera::advance(camera,*goal,seconds)) goal.reset();
    if (!keys.empty()) {
        auto down=[this](int key,int arrow){return keys.contains(key) || keys.contains(arrow);};
        int forward=down(Qt::Key_W,Qt::Key_Up)-down(Qt::Key_S,Qt::Key_Down);
        int right=down(Qt::Key_D,Qt::Key_Right)-down(Qt::Key_A,Qt::Key_Left);
        editor_camera::fly(camera,goal ? &*goal : nullptr,forward,right,seconds);
    }
    if (keys.empty() && !goal) elapsed.invalidate();
    return elapsed.isValid();
}

bool CameraNavigation::key(QKeyEvent* e) {
    const auto key=e->key();
    if (e->type()==QEvent::KeyRelease) {
        if (!keys.contains(key)) return false;
        if (!e->isAutoRepeat()) {
            // Account for a short tap even if it fell between two paints.
            advance();
            keys.erase(key);
            if (keys.empty() && !goal) elapsed.invalidate();
            view.update();
        }
        return true;
    }
    if (!available() || (e->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier)))
        return false;
    switch (key) {
    case Qt::Key_Up: case Qt::Key_W:
    case Qt::Key_Down: case Qt::Key_S:
    case Qt::Key_Left: case Qt::Key_A:
    case Qt::Key_Right: case Qt::Key_D:
        if (!e->isAutoRepeat()) {
            advance();
            keys.insert(key);
            wake();
        }
        break;
    case Qt::Key_Comma: command(ID_CAMERA_PAN_LEFT);break;
    case Qt::Key_Period: command(ID_CAMERA_PAN_RIGHT);break;
    case Qt::Key_PageUp: command(ID_CAMERA_TILT_DOWN);break;
    case Qt::Key_PageDown: command(ID_CAMERA_TILT_UP);break;
    case Qt::Key_I: command(ID_CAMERA_ZOOM_IN);break;
    case Qt::Key_O: command(ID_CAMERA_ZOOM_OUT);break;
    case Qt::Key_F: command(ID_CAMERA_ZOOM_EXTENTS);break;
    default: return false;
    }
    return true;
}

void CameraNavigation::command(unsigned id) {
    if (!available()) return;
    if (id==ID_CAMERA_ZOOM_EXTENTS || id==ID_CAMERA_LOOK_AT) {
        bool lookOnly=id==ID_CAMERA_LOOK_AT;
        auto bounds=view.focusBounds(-1);
        if (!bounds.valid && !lookOnly) {
            for (auto v:view.geometry.vertices) bounds.include({v.x,v.y,v.z});
            for (const auto& m:view.frame.meshes) {
                if (m.drawBehind || !m.visible || m.model.empty()) continue;
                const auto& model=view.models->get(m.model);
                const auto transform=entities::matrix(m);
                for (auto p:model.vertices(model.pose(m.animation,m.time)))
                    bounds.include(transform.map(QVector3D(p.x,p.y,p.z)));
            }
        }
        if (bounds.valid)
            editor_camera::frame(target(),bounds,float(std::max(1,view.width()))/std::max(1,view.height()),lookOnly);
    } else editor_camera::command(target(),id);
}

void CameraNavigation::beginOrbit(QMouseEvent* event) {
    if (!available()) return;
    capture=event->globalPosition().toPoint();
    view.setCursor(Qt::BlankCursor);
}

bool CameraNavigation::orbit(QMouseEvent* event) {
    if (!capture || !(event->buttons() & Qt::RightButton)) return false;
    if (!available()) {endOrbit();return true;}
    auto delta=event->globalPosition().toPoint()-*capture;
    if (!delta.isNull()) {
        editor_camera::orbit(target(),delta.x(),delta.y());
        // OpenRBX WRAP_CENTER keeps the pointer at the grab point while
        // turning. Only a live right-button grab can reposition it.
        if (event->spontaneous() && view.isActiveWindow() && view.hasFocus())
            QCursor::setPos(*capture);
    }
    return true;
}

void CameraNavigation::endOrbit() {
    if (!capture) return;
    capture.reset();
    view.unsetCursor();
}
