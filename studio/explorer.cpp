#include "studio.h"
#include "content_paths.h"
#include "material_browser.h"
#include "grid_editor.h"
#include "viewport.h"
#include "PaneCaption.h"
#include "inspector.h"
#include "ImageManager.h"
#include "CommandIds.h"
#include "TreeWidget.h"
#include "explorer_drag.h"
#include <QApplication>
#include <QDockWidget>
#include <QFileDialog>
#include <QDir>
#include <QMenu>
#include <QMessageBox>
#include <QStatusBar>
#include <QShortcut>
#include <QTabWidget>
#include <QTimer>

#include "icons.h"

void Studio::createExplorer() {
    auto panel=[this](QString name,QWidget* body,Qt::DockWidgetArea area=Qt::RightDockWidgetArea) {
        auto pane=new QDockWidget(name,this);
        pane->setObjectName(name);
        auto caption=new PaneCaption(pane);
        caption->onPin([pane]{pane->setFloating(!pane->isFloating());});
        pane->setTitleBarWidget(caption);
        pane->setWidget(body);
        pane->setProperty("dockingSize",QSize(250,300));
        addDockWidget(area,pane);
        resizeDocks({pane},{250},Qt::Horizontal);
        auto toggle=pane->toggleViewAction();
        viewMenu->addAction(toggle);
        return pane;
    };
    explorer=createExplorerTree([this](int target,bool preview){return moveTree(target,preview);});
    auto focus=new QShortcut(QKeySequence(Qt::Key_F),explorer,[this] {
        if (tabs->currentWidget()==viewport) viewport->cameraCommand(ID_CAMERA_ZOOM_EXTENTS);
    });
    focus->setContext(Qt::WidgetShortcut);
    explorer->setColumnCount(1);
    explorer->setHeaderHidden(true);
    explorer->setRootIsDecorated(true);
    explorer->setEditTriggers(QAbstractItemView::NoEditTriggers);
    explorer->setExpandsOnDoubleClick(false);
    explorer->setAutoScroll(false);
    explorer->setIconSize(QSize(16,16));
    auto treeDock=panel("Explorer",explorer);
    properties=new Inspector;
    bindReferences();
    auto propertyDock=panel("Properties",properties);
    propertyDock->toggleViewAction()->setIcon(ImageManager::instance().icon(ID_VIEW_PROPERTIES));
    properties->change=[this](QString key,QString text){
        return viewport->hasSelection()?editGeometry(key,text):editProperty(key,text);
    };
    properties->browseModel=[this]{
        if (selected<0 || doc.objects.at(selected).type!="MeshEntity") return;
        const auto& path=doc.objects.at(selected).properties.at("Model");
        auto chosen=viewport->chooseModel(QString::fromStdString(path).mid(1,int(path.size())-2));
        if (!chosen.isEmpty()) editProperty("Model",'"'+chosen+'"');
    };
    properties->browseFile=[this]{
        if (selected<0 || file.isEmpty() || doc.objects.at(selected).type!="FileNameValue") return;
        QDir root(projectDirectory(file));
        auto chosen=QFileDialog::getOpenFileName(this,tr("Choose File"),root.path(),
            tr("Assets (*.png *.anim *.fmd *.wav *.ffs);;All files (*)"));
        if (chosen.isEmpty()) return;
        auto path=root.relativeFilePath(chosen);
        if (path.startsWith("../") || QDir::isAbsolutePath(path)) {
            statusBar()->showMessage(tr("Choose a file inside the project directory."),5000);
            return;
        }
        if (QFileInfo(chosen).absoluteDir()==QFileInfo(file).absoluteDir() && chosen.endsWith(".ffs",Qt::CaseInsensitive))
            path=QFileInfo(chosen).fileName();
        for (QString folder:{"vram/","models/","sounds/"})
            if (path.startsWith(folder,Qt::CaseInsensitive)) {path.remove(0,folder.size());break;}
        editProperty("Value",'"'+path+'"');
    };
    splitDockWidget(treeDock,propertyDock,Qt::Vertical);
    resizeDocks({treeDock,propertyDock},{300,300},Qt::Vertical);
    browser=new MaterialBrowser;
    browser->refreshed=[this]{viewport->reloadMaterials();};
    browser->apply=[this](QString path,int mode,double radius){paintMaterial(path,mode,radius);};
    materialDock=panel("Materials",browser,Qt::LeftDockWidgetArea);
    materialDock->toggleViewAction()->setIcon(silk("paintcan"));
    materialDock->hide();
    gridDock=panel("Collision Grid",new GridEditor(viewport,doc),Qt::LeftDockWidgetArea);
    gridDock->hide();
    bindGrid();
    explorer->setSelectionMode(QAbstractItemView::ExtendedSelection);
    treeActions();
    entityTools();
    connect(explorer,&QTreeWidget::itemSelectionChanged,this,&Studio::selectionChanged);
    connect(explorer,&QTreeWidget::itemDoubleClicked,this,[this](QTreeWidgetItem* item){
        auto idx=item->data(0,Qt::UserRole).toInt();
        if (doc.objects.at(idx).type=="Script") editScript(idx);
        else if (doc.objects.at(idx).type=="Folder" && doc.objects.at(idx).name=="Collision Grid") {
            tabs->setCurrentWidget(viewport);
            gridDock->show();
            gridDock->raise();
        }
        else if (doc.objects.at(idx).type=="CameraZone" || doc.objects.at(idx).type=="CameraRegion" ||
                 doc.objects.at(idx).type=="Path" || doc.objects.at(idx).type=="UVAnimation" ||
                 (doc.objects.at(idx).type=="Sound" && doc.objects.at(idx).properties.contains("Position")) ||
                 doc.objects.at(idx).type.ends_with("Segment") ||
                 doc.objects.at(idx).type=="GridSquare" || doc.objects.at(idx).type=="GridStack" ||
                 doc.objects.at(idx).type=="FormSquare" ||
                 doc.objects.at(idx).type=="CollisionPoint" || entities::isVolume(doc.objects.at(idx).type) ||
                 doc.objects.at(idx).type=="MeshEntity" || doc.objects.at(idx).type=="SpriteBillboard") {
            tabs->setCurrentWidget(viewport);
            viewport->focusRoute();
            item->setExpanded(true);
        }
        else if (doc.objects.at(idx).type=="Camera" && doc.objects.at(idx).properties.count("Heading"))
            toggleCamera();
        else item->setExpanded(!item->isExpanded());
    });
}

void Studio::rebuildTree(int focusIndex) {
    QSignalBlocker rebuilding(explorer);
    std::set<int> expanded;
    for (QTreeWidgetItemIterator it(explorer);*it;++it)
        if ((*it)->isExpanded()) expanded.insert((*it)->data(0,Qt::UserRole+1).toInt());
    explorer->clear();
    std::map<int,QTreeWidgetItem*> nodes;
    for (size_t i=0;i<doc.objects.size();i++) {
        auto& obj=doc.objects[i];
        auto item=obj.parent?new QTreeWidgetItem(nodes.at(obj.parent)):new QTreeWidgetItem(explorer);
        item->setText(0,QString::fromStdString(obj.name));
        item->setToolTip(0,QString::fromStdString(obj.type));
        item->setData(0,Qt::UserRole,int(i));
        item->setData(0,Qt::UserRole+1,obj.id);
        item->setIcon(0,objectIcon(obj.type));
        nodes[obj.id]=item;
        if (obj.type=="Workspace" || obj.type=="Lighting" || expanded.contains(obj.id)) item->setExpanded(true);
    }
    auto focus=nodes.at(doc.objects.at(focusIndex).id);
    for (auto p=focus->parent();p;p=p->parent()) p->setExpanded(true);
    explorer->setCurrentItem(focus);
    explorer->scrollToItem(focus);
    rebuilding.unblock();
    selectionChanged();
}

void Studio::selectionChanged() {
    selection.clear();
    for (auto item:explorer->selectedItems()) selection.push_back(item->data(0,Qt::UserRole).toInt());
    updateTreeActions();
    inspect(selection.empty()?-1:selection.front());
}

void Studio::inspect(int index) {
    bool single=selection.size()==1;
    if (!single || editingCamera!=index) leaveCamera();
    viewport->clearSelection();
    selected=index;
    viewport->selectRoute(doc,single?index:-1);
    viewport->selectObjects(doc,selection);
    viewport->selectSurfaces(doc,selection);
    bool camera=single && doc.objects[index].type=="Camera" && doc.objects[index].properties.count("Heading");
    cameraAction->setEnabled(camera);
    if (camera && editingCamera<0)
        statusBar()->showMessage("Double-click the Camera to edit its view. Position is relative to the player.",7000);
    inspectProperties();
}
