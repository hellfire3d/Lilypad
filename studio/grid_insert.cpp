#include "studio.h"
#include "grid_tiles.h"
#include "viewport.h"
#include <QDockWidget>
#include <QStatusBar>
#include <algorithm>

void Studio::insertCollision() {
    const auto& elements=viewport->selection.elements;
    if (viewport->tool!=Tool::Face || elements.empty() || stopAction->isEnabled()) {
        statusBar()->showMessage("Select faces in edit mode first.");
        return;
    }
    std::set<int> linked;
    for (const auto& obj:doc.objects)
        if (obj.type=="GridSquare" && obj.properties.contains("Surface"))
            linked.insert(std::stoi(obj.properties.at("Surface")));
    std::vector<GridLayer> layers;
    for (auto& e:elements) if (linked.insert(e.face).second)
        layers.push_back(gridFace(viewport->mesh(),e.face));
    if (layers.empty()) {selectCollision();return;}
    // Positive Y is down. Preserve the order of existing layers.
    std::stable_sort(layers.begin(),layers.end(),[](auto& a,auto& b){return a.y>b.y;});
    addGridLayers(layers);
}

void Studio::addGridLayers(const std::vector<GridLayer>& layers) {
    if (layers.empty() || stopAction->isEnabled()) return;
    auto& mesh=viewport->mesh();
    auto size=doc.objects.size(),vertices=mesh.vertices.size();
    std::set<int> added;
    try {
        added=appendGridLayers(doc,mesh,layers);
        viewport->refresh(doc);
    } catch (const std::exception& ex) {
        doc.objects.resize(size);
        mesh.vertices.resize(vertices);
        statusBar()->showMessage(ex.what());
        return;
    }
    history.beginMacro(tr("Add grid tiles"));
    if (vertices!=mesh.vertices.size()) commitGeometry();
    rememberInsertion(size);
    history.endMacro();
    rebuildTree(*added.begin());
    gridDock->show();
    gridDock->raise();
    viewport->picked(added,{});
    statusBar()->showMessage(tr("Added %1 collision layers. Existing links preserved.").arg(added.size()));
}
