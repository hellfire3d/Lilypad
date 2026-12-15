#include "studio.h"
#include "icons.h"
#include "tree_change.h"
#include "value_objects.h"
#include "viewport.h"
#include "inspector.h"
#include "TreeWidget.h"
#include <QAction>
#include <QMenu>
#include <QStatusBar>
#include <QTabWidget>
#include <algorithm>

void Studio::treeActions() {
    for (auto action:{clearAction,duplicateAction}) {
        action->setAutoRepeat(false);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        explorer->addAction(action);
        viewport->addAction(action);
    }
    explorer->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(explorer,&QWidget::customContextMenuRequested,this,[this](QPoint p){
        auto item=explorer->itemAt(p);
        if (!item) return;
        if (!item->isSelected()) explorer->setCurrentItem(item,0,QItemSelectionModel::ClearAndSelect);
        QMenu menu(explorer);
        menu.addAction(objectIcon("IntValue"),tr("Object Browser"),this,&Studio::browseObjects);
        if (selection.size()==1 && !stopAction->isEnabled() && !wireAction->isChecked()) {
            menu.addAction(objectIcon("Folder"),tr("Insert Folder"),this,[this]{insertObject("Folder");});
            values::menu(menu,[this](const char* type){insertObject(type);});
        }
        if (addRegionAction->isEnabled() || addCameraAction->isEnabled()) {
            menu.addAction(addCameraAction);
            if (addRegionAction->isEnabled()) menu.addAction(addRegionAction);
            menu.addSeparator();
        }
        if (clearAction->isEnabled() && (doc.objects.at(selection.front()).type=="Vector3Value" ||
            doc.objects.at(selection.front()).type=="Script"))
            localPointMenu(menu);
        if (clearAction->isEnabled() && std::all_of(selection.begin(),selection.end(),[this](int i){
            const auto& type=doc.objects.at(i).type;
            return type=="Path" || type.ends_with("Segment");
        })) menu.addAction(silk("vector"),tr("Edit Path Points"),this,[this]{
            properties->commitEdit();
            moveAction->trigger();
            viewport->beginPathPoints();
            statusBar()->showMessage(tr("Select points or drag a box. Shift adds, Ctrl toggles, Esc exits."),8000);
        });
        menu.addAction(duplicateAction);
        menu.addAction(clearAction);
        menu.exec(explorer->viewport()->mapToGlobal(p));
    });
    connect(stopAction,&QAction::changed,this,&Studio::updateTreeActions);
    connect(wireAction,&QAction::toggled,this,&Studio::updateTreeActions);
}

void Studio::updateTreeActions() {
    bool ready=!selection.empty() && !stopAction->isEnabled() && !wireAction->isChecked();
    clearAction->setEnabled(ready);
    duplicateAction->setEnabled(ready);
    const auto* parent=ready?selectedCameraParent():nullptr;
    addRegionAction->setEnabled(parent && parent->type=="CameraZone");
    addCameraAction->setEnabled(parent && (parent->type=="SpawnLocation" ||
        std::count_if(doc.objects.begin(),doc.objects.end(),
            [parent](const Object& obj){return obj.parent==parent->id && obj.type=="Camera";})<4));
}

void Studio::editTree(bool duplicate) {
    if (selection.empty() || stopAction->isEnabled() || wireAction->isChecked()) return;
    properties->commitEdit();
    leaveCamera();
    try {
        auto change=std::make_shared<TreeChange>(doc,viewport->mesh(),selection,duplicate);
        exchangeTree(*change);
        rememberTree([this,change]{exchangeTree(*change);});
        statusBar()->showMessage(duplicate?tr("Duplicated selection"):tr("Cleared selection"),3000);
    } catch (const std::exception& error) {
        statusBar()->showMessage(QString::fromUtf8(error.what()),9000);
    }
}

bool Studio::moveTree(int target,bool preview) {
    if (selection.empty() || stopAction->isEnabled() || wireAction->isChecked()) return false;
    try {
        if (!preview) properties->commitEdit();
        auto move=std::make_shared<TreeMove>(doc,selection,target);
        if (preview) return true;
        exchangeTree(*move);
        rememberTree([this,move]{exchangeTree(*move);});
        return true;
    } catch (const std::exception& error) {
        if (!preview) statusBar()->showMessage(QString::fromUtf8(error.what()),6000);
        return false;
    }
}

void Studio::exchangeTree(TreeEdit& change) {
    leaveCamera();
    std::map<int,QWidget*> editors;
    for (int i=0;i<tabs->count();++i) {
        auto page=tabs->widget(i);
        if (page->property("index").isValid()) editors.emplace(doc.objects.at(page->property("index").toInt()).id,page);
    }
    auto& focus=change.exchange(doc);
    try {viewport->refresh(doc);}
    catch (...) {change.exchange(doc);throw;}
    for (int i=0;i<int(doc.objects.size()) && !editors.empty();++i) {
        auto it=editors.find(doc.objects[i].id);
        if (it==editors.end()) continue;
        it->second->setProperty("index",i);
        editors.erase(it);
    }
    for (auto& [id,page]:editors) delete page;
    // The next Undo belongs to the scene, even when the command came
    // from Explorer with a script tab open.
    tabs->setCurrentWidget(viewport);
    rebuildTree(focus.empty()?0:focus.front());
    if (focus.empty()) explorer->clearSelection();
    if (focus.size()>1) viewport->picked(std::set<int>(focus.begin(),focus.end()),Qt::NoModifier);
}
