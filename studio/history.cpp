#include "studio.h"
#include "viewport.h"
#include "inspector.h"
#include "CommandIds.h"
#include "ImageManager.h"
#include "TreeWidget.h"
#include <QMenu>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QToolBar>

namespace {
// Edits have already been applied and validated when the command is pushed.
// Only store the inactive version of the affected data.
class Change final : public QUndoCommand {
    std::function<void()> exchange;
    bool first=true;
public:
    explicit Change(std::function<void()> swap):exchange(std::move(swap)) {}
    void undo() override {exchange();}
    void redo() override {if (!first) exchange();first=false;}
};
}

void Studio::historyActions(QMenu* menu,QToolBar* bar) {
    history.setUndoLimit(64);
    bar->addSeparator();
    connect(&history,&QUndoStack::cleanChanged,this,[this](bool clean){
        setWindowModified(!clean || scriptChanged);
        updateTitle();
    });
    for (bool undo:{true,false}) {
        auto icon=ImageManager::instance().icon(undo?ID_EDIT_UNDO:ID_EDIT_REDO);
        auto a=menu->addAction(icon,undo?"&Undo":"&Redo");
        a->setShortcuts(undo?QKeySequence::Undo:QKeySequence::Redo);
        bar->addAction(a);
        auto enable=[this,undo,a] {
            a->setEnabled(activeScript() || (undo?history.canUndo():history.canRedo()));
        };
        connect(&history,&QUndoStack::indexChanged,a,enable);
        connect(tabs,&QTabWidget::currentChanged,a,enable);
        enable();
        connect(a,&QAction::triggered,this,[this,undo]{
            if (auto editor=activeScript();editor && editor->hasFocus()) {
                if (undo) editor->undo(); else editor->redo();
                return;
            }
            properties->commitEdit();
            if (stopAction->isEnabled()) endPlay();
            finishCameraEdit();
            viewport->clearSelection();
            if (undo) history.undo(); else history.redo();
            inspect(selected);
        });
    }
}

void Studio::rememberTree(std::function<void()> exchange) {
    history.push(new Change(std::move(exchange)));
}

void Studio::commitGeometry() {
    auto next=viewport->mesh().serialize();
    if (next==doc.geometry) return;
    auto saved=qCompress(QByteArray::fromStdString(doc.geometry),1);
    doc.geometry=std::move(next);
    viewport->update();
    history.push(new Change([this,saved=std::move(saved)]() mutable {
        auto text=qUncompress(saved).toStdString();
        viewport->mesh()=parseGeometry(text);
        saved=qCompress(QByteArray::fromStdString(doc.geometry),1);
        doc.geometry=std::move(text);
        viewport->update();
    }));
}

void Studio::rememberProperties(std::vector<int> indices,std::vector<Object> before) {
    // Text tabs own script history, including edits made after a property change.
    for (auto& obj:before) std::string().swap(obj.script);
    history.push(new Change([this,indices=std::move(indices),saved=std::move(before)]() mutable {
        bool renamed=false;
        for (size_t i=0;i<indices.size();++i) {
            auto& obj=doc.objects.at(indices[i]);
            obj.properties.swap(saved[i].properties);
            if (obj.name==saved[i].name) continue;
            obj.name.swap(saved[i].name);
            renamed=true;
            auto name=QString::fromStdString(obj.name);
            for (int j=0;j<tabs->count();++j)
                if (tabs->widget(j)->property("index").isValid() && tabs->widget(j)->property("index").toInt()==indices[i])
                    tabs->setTabText(j,name);
        }
        if (renamed) for (QTreeWidgetItemIterator it(explorer);*it;++it) {
            auto index=(*it)->data(0,Qt::UserRole).toInt();
            (*it)->setText(0,QString::fromStdString(doc.objects.at(index).name));
        }
        viewport->refresh(doc);
        if (editingCamera>=0) {
            try {syncCamera();}
            catch (const std::exception&) {leaveCamera();}
        }
    }));
}

void Studio::rememberInsertion(size_t start) {
    // Insertions append the entire subtree, including any new GUI parents.
    history.push(new Change([this,start,previous=selected,saved=std::vector<Object>{}]() mutable {
        leaveCamera();
        int focus=previous<0?0:previous;
        if (saved.empty()) {
            for (int i=tabs->count()-1;i>=0;--i) {
                auto page=tabs->widget(i);
                if (page!=viewport && page->property("index").toUInt()>=start) delete page;
            }
            auto first=doc.objects.begin()+start;
            std::move(first,doc.objects.end(),std::back_inserter(saved));
            doc.objects.resize(start);
        } else {
            std::move(saved.begin(),saved.end(),std::back_inserter(doc.objects));
            saved.clear();
            focus=int(doc.objects.size()-1);
        }
        viewport->refresh(doc);
        rebuildTree(focus);
    }));
}
