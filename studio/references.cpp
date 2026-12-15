#include "studio.h"
#include "icons.h"
#include "inspector.h"
#include "viewport.h"
#include "TreeWidget.h"
#include <QApplication>
#include <QMenu>
#include <QMouseEvent>
#include <QStatusBar>
#include <QTabWidget>
#include <charconv>

void Studio::bindReferences() {
    properties->resetReferences=[this]{cancelReference();};
    properties->referenceMenu=[this](QString key,int id,QSet<int> targets,QPoint anchor) {
        auto menu=new QMenu(properties);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        auto pick=menu->addAction(silk("cursor"),tr("Pick %1…").arg(key),this,
            [this,key,targets=std::move(targets)] {
                pickReference(key,targets);
            });
        pick->setEnabled(!stopAction->isEnabled());
        auto reveal=menu->addAction(silk("folder_go"),tr("Show in Explorer"),this,
            [this,id]{revealReference(id,false);});
        reveal->setEnabled(id>0);
        for (const auto& obj:doc.objects) if (obj.id==id) {
            if (obj.type=="MeshEntity" || obj.type=="SpriteBillboard" || obj.type=="Path" ||
                obj.type=="UVAnimation" || obj.type=="FormSquare" || obj.type.ends_with("Segment") ||
                (obj.type=="Sound" && obj.properties.contains("Position"))) {
                menu->addAction(silk("zoom"),tr("Focus in View"),this,
                    [this,id]{revealReference(id,true);})->setEnabled(!stopAction->isEnabled());
            }
            break;
        }
        menu->popup(anchor);
    };
}

void Studio::revealReference(int id,bool focus) {
    for (QTreeWidgetItemIterator it(explorer);*it;++it) {
        auto item=*it;
        if (item->data(0,Qt::UserRole+1).toInt()!=id) continue;
        int index=item->data(0,Qt::UserRole).toInt();
        const auto& type=doc.objects.at(index).type;
        if (focus && (type=="MeshEntity" || type=="SpriteBillboard")) {
            tabs->setCurrentWidget(viewport);
            viewport->focusRoute(index);
            return;
        }
        for (auto p=item->parent();p;p=p->parent()) p->setExpanded(true);
        explorer->setCurrentItem(item,0,QItemSelectionModel::ClearAndSelect);
        explorer->scrollToItem(item);
        if (focus) {
            tabs->setCurrentWidget(viewport);
            viewport->focusRoute();
        }
        return;
    }
}

void Studio::pickReference(QString key,QSet<int> targets) {
    cancelReference();
    pendingReference=key;
    availableTargets=std::move(targets);
    qApp->installEventFilter(this);
    bool scene=!wireAction->isChecked() && !stopAction->isEnabled() && tabs->currentWidget()==viewport;
    statusBar()->showMessage(scene
        ?tr("Pick %1 in Explorer or the scene. Esc cancels.").arg(key)
        :tr("Pick %1 in Explorer. Esc cancels.").arg(key));
}

void Studio::cancelReference() {
    if (pendingReference.isEmpty()) return;
    qApp->removeEventFilter(this);
    pendingReference.clear();
    availableTargets.clear();
    statusBar()->clearMessage();
}

void Studio::chooseReference(int index) {
    if (index<0 || index>=int(doc.objects.size())) return;
    const auto& target=doc.objects[index];
    int id=target.id;
    if (pendingReference=="Path") {
        if (target.type.ends_with("Segment")) id=target.parent;
        else if (auto path=target.properties.find("Path");path!=target.properties.end()) {
            const auto& link=path->second;
            if (link.starts_with("@")) std::from_chars(link.data()+1,link.data()+link.size(),id);
        }
    }
    if (id<=0 || !availableTargets.contains(id)) {
        statusBar()->showMessage(tr("%1 cannot be used for %2. Pick another object or press Esc.")
                                 .arg(QString::fromStdString(target.name),pendingReference));
        return;
    }
    auto key=pendingReference;
    cancelReference();
    auto link="@"+QString::number(id);
    if (!properties->change(key,link)) return;
    if (viewport->hasSelection()) inspectGeometry();
    else inspectProperties();
}

bool Studio::eventFilter(QObject* receiver,QEvent* event) {
    if (pendingReference.isEmpty()) return QMainWindow::eventFilter(receiver,event);
    if (event->type()==QEvent::ApplicationDeactivate || event->type()==QEvent::Shortcut) {
        cancelReference();
    } else if (event->type()==QEvent::KeyPress) {
        if (static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
            cancelReference();
            return true;
        }
    } else if (event->type()==QEvent::MouseButtonPress) {
        auto mouse=static_cast<QMouseEvent*>(event);
        auto point=mouse->pos();
        if (mouse->button()==Qt::LeftButton && receiver==explorer->viewport()) {
            if (auto item=explorer->itemAt(point)) {
                // Leave the expansion indicator usable during a pick.
                if (point.x()<explorer->visualItemRect(item).left()) return false;
                chooseReference(item->data(0,Qt::UserRole).toInt());
            }
            return true;
        }
        if (receiver==viewport && mouse->button()==Qt::LeftButton) {
            chooseReference(viewport->objectAt(point));
            return true;
        }
        if (receiver!=viewport && receiver!=explorer && !explorer->isAncestorOf(qobject_cast<QWidget*>(receiver)))
            cancelReference();
    }
    return QMainWindow::eventFilter(receiver,event);
}
