#include "decimal.h"
#include "studio.h"
#include "content_paths.h"
#include "grid_snap.h"
#include "icons.h"
#include "viewport.h"
#include <QActionGroup>
#include <QMenu>
#include "CommandIds.h"
#include "ImageManager.h"
#include <QAction>
#include "inspector.h"
#include "uv_editor.h"
#include "texture_playback.h"
#include <QFileInfo>
#include <QDockWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>

namespace {
QString coordinates(Vec v) {
    return QString::fromStdString(decimal::number(v.x)+" "+decimal::number(v.y)+" "+decimal::number(v.z));
}
}

void Studio::geometryTools(QToolBar* bar,QMenu* tools) {
    auto operations=new QActionGroup(bar);
    auto button=[&](unsigned id,QString title){
        auto action=bar->addAction(ImageManager::instance().icon(id),title);
        action->setCheckable(true);
        operations->addAction(action);
        return action;
    };
    auto select=button(ID_TOOL_DRAG,"Select");
    auto move=button(ID_TOOL_MOVE_AXIS,"Move on axis");
    moveAction=move;
    auto resize=button(ID_TOOL_RESIZE,"Resize objects or extrude edges and faces");
    select->setChecked(true);
    addGridSnap(bar,tools,viewport);
    bar->addSeparator();
    bar->addAction(wireAction);
    auto preview=viewMenu->addAction(silk("picture"),"Preview Textures While Editing");
    preview->setToolTip("Show textures and shading without clearing the geometry selection");
    preview->setCheckable(true);
    preview->setEnabled(false);
    bar->addAction(preview);
    connect(preview,&QAction::toggled,viewport,&Viewport::previewTextures);
    addTexturePlayback(bar,preview,viewport);
    auto enablePreview=[this,preview]{
        bool active=wireAction->isChecked() && !stopAction->isEnabled();
        if (!active) preview->setChecked(false);
        preview->setEnabled(active);
    };
    connect(wireAction,&QAction::toggled,preview,enablePreview);
    connect(stopAction,&QAction::enabledChanged,preview,enablePreview);
    auto modes=new QActionGroup(bar);
    modes->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
    for (auto [label,mode]:{std::pair("Vertex",Tool::Vertex),std::pair("Edge",Tool::Edge),
                            std::pair("Face",Tool::Face)}) {
        auto icon=mode==Tool::Vertex?"shape_handles":mode==Tool::Edge?"vector":"shape_square";
        auto a=bar->addAction(silk(icon),label);
        a->setCheckable(true);
        modes->addAction(a);
        connect(a,&QAction::triggered,this,[this,mode,move,resize](bool checked){
            if (stopAction->isEnabled()) endPlay();
            tabs->setCurrentWidget(viewport);
            viewport->tool=checked?mode:Tool::None;
            wireAction->setChecked(checked);
            inspect(selected);
            if (checked) {
                if (mode==Tool::Vertex || !resize->isChecked()) {
                    move->setChecked(true);
                    viewport->operation=Operation::Move;
                }
                statusBar()->showMessage("Click or drag a box. Shift adds, Ctrl toggles.");
            }
        });
    }
    connect(operations,&QActionGroup::triggered,this,[this,modes,move,resize](QAction* action){
        if (gridDock) gridDock->hide();
        if (stopAction->isEnabled()) endPlay();
        tabs->setCurrentWidget(viewport);
        if (action==resize && viewport->tool==Tool::Vertex)
            modes->actions()[2]->trigger();
        else if (wireAction->isChecked() && viewport->tool==Tool::None)
            modes->actions()[action==resize?2:0]->trigger();
        action->setChecked(true);
        if (action!=move) viewport->endLocalPoints();
        viewport->operation=action==move?Operation::Move:action==resize?Operation::Extrude:Operation::Select;
        viewport->update();
        statusBar()->showMessage(action->toolTip());
    });
    connect(wireAction,&QAction::toggled,this,[this,modes,select](bool checked){
        if (checked) leaveCamera();
        viewport->setWireframe(checked);
        if (!checked) {
            if (auto a=modes->checkedAction()) a->setChecked(false);
            viewport->tool=Tool::None;
            viewport->operation=Operation::Select;
            select->setChecked(true);
            if (selected<int(doc.objects.size())) inspect(selected);
        }
    });
    bar->addSeparator();
    bar->addAction(silk("layers"),"Extrude by...",this,&Studio::extrude);
    bar->addAction(silk("paintcan"),"Materials",this,&Studio::assignMaterial);
    bar->addAction(silk("shape_square_edit"),"Edit texture coordinates",this,[this]{
        properties->commitEdit();
        if (viewport->tool!=Tool::Face || !viewport->hasSelection() || stopAction->isEnabled()) {
            statusBar()->showMessage("Select textured faces in edit mode first.");
            return;
        }
        auto& mesh=viewport->mesh();
        std::set<int> faces;
        for (auto& e:viewport->selection.elements) {
            auto& f=mesh.faces.at(e.face);
            if (f.material=="-" || (f.flags&2)) {
                statusBar()->showMessage("Select only textured faces without environment mapping.");
                return;
            }
            faces.insert(e.face);
        }
        auto root=fs::path(projectDirectory(file).toStdWString())/"vram";
        if (editUVs(this,root,mesh,faces)) {
            commitGeometry();
            inspectGeometry();
        }
    });
    bar->addAction(silk("shape_square_link"),"Show collision layers for selected faces",this,&Studio::selectCollision);
    viewport->inspect=[this]{inspectGeometry();};
    viewport->previewCoordinate=[this](QString k,QString v){properties->coordinate(k,v);};
    viewport->commit=[this]{commitGeometry();};
    viewport->dragging=[this]{
        if (viewport->operation!=Operation::Move || viewport->selection.elements.size()!=1) return;
        for (auto id:viewport->selection.ids)
            properties->coordinate("Vertex "+QString::number(id),coordinates(viewport->mesh().vertices[id]));
    };
}
