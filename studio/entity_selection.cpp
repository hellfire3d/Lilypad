#include "studio.h"
#include "viewport.h"
#include "TreeWidget.h"
#include <QStatusBar>

void Studio::entityTools() {
    viewport->picked=[this](const std::set<int>& hits,Qt::KeyboardModifiers mods) {
        QSignalBlocker block(explorer);
        if (!(mods&(Qt::ControlModifier|Qt::ShiftModifier))) explorer->clearSelection();
        QTreeWidgetItem* first=nullptr;
        for (QTreeWidgetItemIterator it(explorer);*it;++it) {
            auto item=*it;
            if (!hits.contains(item->data(0,Qt::UserRole).toInt())) continue;
            item->setSelected(!(mods&Qt::ControlModifier) || !item->isSelected());
            if (!item->isSelected()) continue;
            for (auto p=item->parent();p;p=p->parent()) p->setExpanded(true);
            if (!first) first=item;
        }
        if (first) {
            explorer->setCurrentItem(first,0,QItemSelectionModel::NoUpdate);
            explorer->scrollToItem(first);
        }
        block.unblock();
        selectionChanged();
    };
    viewport->changed=[this](entities::Objects edits) {
        std::vector<int> indices;
        std::vector<Object> before;
        for (auto& [index,obj]:edits) {
            if (doc.objects.at(index).properties==obj.properties) continue;
            indices.push_back(index);
            before.push_back(std::move(doc.objects[index]));
            doc.objects[index]=std::move(obj);
        }
        if (indices.empty()) return;
        try {viewport->refresh(doc);}
        catch (const std::exception& ex) {
            for (size_t i=0;i<indices.size();++i) doc.objects[indices[i]]=std::move(before[i]);
            statusBar()->showMessage(QString::fromUtf8(ex.what()));
            return;
        }
        rememberProperties(std::move(indices),std::move(before));
        inspect(selected);
    };
}
