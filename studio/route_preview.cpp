#include "viewport.h"

void Viewport::resetSegments() {
    pathPoints.delta={};
    if (routePreview.lines.empty() && routePreview.edits.empty()) return;
    routePreview={};
    // Keep the current camera and texture animation clock while restoring poses.
    for (size_t i=0;i<frame.meshes.size();++i) {
        frame.meshes[i].position=editFrame.meshes[i].position;
        frame.meshes[i].axes=editFrame.meshes[i].axes;
    }
    for (size_t i=0;i<frame.sprites.size();++i) {
        frame.sprites[i].position=editFrame.sprites[i].position;
        frame.sprites[i].tangent=editFrame.sprites[i].tangent;
    }
}

void Viewport::previewSegments() {
    auto change=entityDrag.transform();
    if (pathPoints.active()) {
        auto d=pathPoints.snapped(objects,change.map(QVector3D()));
        if (pathPoints.delta==d) return;
        resetSegments();
        pathPoints.delta=d;
        routePreview.edits=pathPoints.edits(objects);
        if (routePreview.edits.empty()) {pathPoints.delta={};return;}
    } else {
        resetSegments();
        if (change.isIdentity()) return;
        routePreview.edits=PathPoints::transformed(objects,change);
        if (routePreview.edits.empty()) return;
    }
    try {routePreview.lines=editor->routes(nullptr,&routePreview.edits,&frame);}
    catch (const std::exception& ex) {resetSegments();fail(ex);}
}
