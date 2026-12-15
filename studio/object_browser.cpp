#include "scripting_api.h"
#include "studio.h"
#include "viewport.h"
#include "TreeWidget.h"
#include "SplitterPane.h"
#include "WhidbeyStyle.h"
#include <QApplication>
#include <QPainter>
#include <QSplitter>
#include <QTabWidget>
#include <QTextBrowser>
#include <functional>

namespace {
void describeModel(api::Members& members,Viewport& view,const Object& object) {
    try {
        const auto& model=view.modelFor(object);
        QStringList clips,parts;
        for (const auto& [name,range]:model.actions())
            clips<<QString("%1 (%2 %3)").arg(QString::fromStdString(name)).arg(range.second)
                .arg(range.second==1?"tick":"ticks");
        for (const auto& entry:model.namedParts()) parts<<QString::fromStdString(entry.first);
        auto list=[](const QStringList& items,QString noun) {
            return " The saved model has "+(items.isEmpty()?"no "+noun:("these "+noun+" — "+items.join(", ")))+".";
        };
        for (auto key:{"GetAnimations","Play","GetAnimationLength","Animation"})
            members[key].description+=list(clips,"clips");
        for (auto key:{"GetPartNames","GetPartFrame","GetVertexPosition"})
            members[key].description+=list(parts,"named parts");
    } catch (const std::exception&) {
        for (auto key:{"GetAnimations","GetPartNames"})
            members[key].description+=" The saved model could not be loaded.";
    }
}

// OpenRBX Client/Studio/ObjectBrowser.cpp, descriptor strip and three panes.
QIcon symbol(int index) {
    static const auto icons=[] {
        QPixmap strip(":/res/bitmap_196.bmp");
        strip.setMask(strip.createMaskFromColor(strip.toImage().pixel(0,0)));
        QVector<QIcon> list;
        for (int i=0;i+16<=strip.width();i+=16) list.append(QIcon(strip.copy(i,0,16,16)));
        return list;
    }();
    return icons.value(index);
}

TreeWidget* tree(QSplitter* splitter,bool ring) {
    auto list=new TreeWidget;
    list->setHeaderHidden(true);
    list->setRootIsDecorated(false);
    list->setFrameShape(QFrame::NoFrame);
    list->setIconSize({16,16});
    splitter->addWidget(new SplitterPane(list,{2,2,2,2},ring,splitter));
    return list;
}

class Browser final:public QWidget {
    QSplitter *horizontal=new QSplitter(Qt::Horizontal,this);
    TreeWidget *classes=tree(horizontal,false);
    QSplitter *vertical=new QSplitter(Qt::Vertical,horizontal);
    TreeWidget *members=tree(vertical,true);
    QTextBrowser *details=new QTextBrowser;
    api::Classes catalog;
    int instance=-1;
    int left=204;
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        WhidbeyStyle::drawClientEdge(&painter,rect());
    }
    void resizeEvent(QResizeEvent*) override {
        int edge=WhidbeyStyle::clientEdgeWidth;
        auto area=rect().adjusted(edge,edge,-edge,-edge);
        int top=std::max(54,area.height()-146);
        horizontal->setGeometry(area);
        horizontal->setSizes({left,std::max(0,area.width()-left-2)});
        vertical->setSizes({top,std::max(0,area.height()-top-2)});
    }
    void populate(QTreeWidgetItem* item) {
        members->clear();
        if (!item) return;
        const auto& group=catalog[item->text(0)];
        for (auto kind:{api::Function,api::Property,api::Event}) {
            for (auto i=group.cbegin();i!=group.cend();++i) if (i->kind==kind) {
                auto row=new QTreeWidgetItem(members);
                row->setText(0,kind==api::Function?i->declaration:i.key());
                row->setIcon(0,symbol(kind));
                row->setData(0,Qt::UserRole,i.key());
                row->setData(0,Qt::UserRole+1,i->source);
                row->setData(0,Qt::UserRole+2,i->line);
                row->setData(0,Qt::UserRole+3,i->group);
                row->setData(0,Qt::UserRole+4,i->target);
            }
        }
        details->setHtml("<b>class "+item->text(0).toHtmlEscaped()+"</b>");
    }
    void describe(QTreeWidgetItem* item) {
        if (!item || !classes->currentItem()) return;
        auto name=classes->currentItem()->text(0);
        const auto& member=catalog[name][item->data(0,Qt::UserRole).toString()];
        auto html="<b>"+member.declaration.toHtmlEscaped()+"</b><br>Member of <b>"+name.toHtmlEscaped()+"</b>";
        if (!member.description.isEmpty()) html+="<p><b>Summary</b><br>"+member.description.toHtmlEscaped()+"</p>";
        details->setHtml(html);
    }
public:
    Browser(std::function<void(int,int)> openScript,std::function<void(int)> reveal) {
        setObjectName("ObjectBrowser");
        horizontal->setHandleWidth(2);
        vertical->setHandleWidth(2);
        horizontal->setStretchFactor(0,0);
        horizontal->setStretchFactor(1,1);
        details->setFont(QApplication::font("QMessageBox"));
        details->setFrameShape(QFrame::NoFrame);
        vertical->addWidget(new SplitterPane(details,{2,2,2,2},true,vertical));
        connect(horizontal,&QSplitter::splitterMoved,this,[this]{left=horizontal->sizes().first();});
        connect(classes,&TreeWidget::currentItemChanged,this,&Browser::populate);
        connect(members,&TreeWidget::currentItemChanged,this,&Browser::describe);
        connect(members,&TreeWidget::itemDoubleClicked,this,[this,openScript,reveal](QTreeWidgetItem* row){
            auto group=row->data(0,Qt::UserRole+3).toString();
            if (!group.isEmpty()) {
                auto matches=classes->findItems(group,Qt::MatchExactly);
                if (!matches.isEmpty()) classes->setCurrentItem(matches.first());
                return;
            }
            int source=row->data(0,Qt::UserRole+1).toInt();
            if (source>=0) openScript(source,row->data(0,Qt::UserRole+2).toInt());
            else if (int target=row->data(0,Qt::UserRole+4).toInt()) reveal(target);
        });
    }
    void refresh(const Document& doc,Viewport& view,int selected) {
        auto last=classes->currentItem()?classes->currentItem()->text(0):QString();
        auto key=members->currentItem()?members->currentItem()->data(0,Qt::UserRole).toString():QString();
        classes->clear();
        catalog=api::catalog(doc,view.currentScene(),selected);
        QString focus="game";
        int id=0;
        if (selected>=0 && selected<int(doc.objects.size())) {
            const auto& obj=doc.objects[selected];
            id=obj.id;
            focus=QString::fromStdString(obj.type+" — "+obj.name);
            if (obj.type=="MeshEntity") describeModel(catalog[focus],view,obj);
        }
        if (id==instance && catalog.contains(last)) focus=last;
        instance=id;
        for (auto i=catalog.cbegin();i!=catalog.cend();++i) {
            auto row=new QTreeWidgetItem(classes);
            row->setIcon(0,symbol(api::Class));
            row->setText(0,i.key());
            if (i.key()==focus) classes->setCurrentItem(row);
        }
        if (last==focus) {
            for (int i=0;i<members->topLevelItemCount();i++) {
                auto row=members->topLevelItem(i);
                if (row->data(0,Qt::UserRole)==key) members->setCurrentItem(row);
            }
        }
        classes->scrollToItem(classes->currentItem());
    }
};
}

void Studio::browseObjects() {
    auto page=static_cast<Browser*>(tabs->findChild<QWidget*>("ObjectBrowser"));
    if (!page) {
        page=new Browser([this](int index,int line){
            if (index>=int(doc.objects.size()) || doc.objects[index].type!="Script") return;
            showScriptLine(index,line);
        },[this](int id){revealReference(id,false);});
        tabs->addTab(page,symbol(api::Class),tr("Object Browser"));
        auto update=[this,page] {
            if (tabs->currentWidget()==page) page->refresh(doc,*viewport,selected);
        };
        connect(explorer,&TreeWidget::itemSelectionChanged,page,update,Qt::QueuedConnection);
        connect(&history,&QUndoStack::indexChanged,page,update,Qt::QueuedConnection);
        connect(tabs,&QTabWidget::currentChanged,page,update,Qt::QueuedConnection);
    }
    tabs->setCurrentWidget(page);
    page->refresh(doc,*viewport,selected);
}
