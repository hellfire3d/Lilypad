#include "grid_editor.h"
#include "viewport.h"
#include "icons.h"
#include <QTreeWidget>
#include <QActionGroup>
#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QStyle>
#include <QToolBar>
#include <QVBoxLayout>
#include <cmath>

// GRID.H. Replace only the landing reaction. Preserve soft landing, extended
// hops, checkpoint, walls, entity directions and unrecognized flags.
static constexpr unsigned landingMask=1|2|4|8|16|32|128|1024|2048|4096;
const std::vector<GridEditor::Surface> GridEditor::surfaces={
    {"Safe",3,{95,178,100}},{"Water",9,{62,142,220}},{"Deadly",5,{212,74,65}},
    {"Bounce",33,{238,188,54}},{"Slippery",17,{76,197,197}},
    {"Simple slide",1025,{130,187,242}},{"Free slide",129,{129,122,209}},
    {"Cliff",2049,{196,125,71}},{"Pop death",4097,{203,91,155}},
    {"Usable only",1,{177,183,191}},{"Blocked",0,{94,99,108}}
};

int GridEditor::category(unsigned flags) {
    if (!(flags&1)) return 10;
    // Same priority as FrogMovement.react for overlapping surface flags.
    for (int i:{7,0,2,8,1,4,5,6,3})
        if (flags & (surfaces[i].bits&~1u)) return i;
    return 9;
}

GridEditor::GridEditor(Viewport* viewport,const Document& document):view(viewport),doc(document) {
    auto column=new QVBoxLayout(this);
    column->setContentsMargins(0,0,0,0);
    column->setSpacing(0);
    auto bar=new QToolBar;
    int unit=style()->pixelMetric(QStyle::PM_SmallIconSize);
    bar->setIconSize({unit,unit});
    auto group=new QActionGroup(bar);
    auto tool=[&](const char* icon,const char* title){
        auto a=bar->addAction(silk(icon),title);
        a->setCheckable(true);
        group->addAction(a);
        return a;
    };
    select=tool("cursor","Select tiles or drag a box");
    draw=tool("shape_square_add","Draw Tiles. Drag over empty cells. Shift-drag fills a rectangle.");
    paint=tool("paintbrush","Paint surfaces. Shift-drag fills a rectangle. Alt-click samples a tile.");
    fill=tool("paintcan","Fill connected tiles with the same surface");
    sample=tool("color_swatch","Sample a tile's surface");
    select->setChecked(true);
    auto cursor=[this]{
        if (dragging) cancel();
        if (select->isChecked()) {
            map->unsetCursor();
            view->unsetCursor();
        } else {
            map->setCursor(Qt::CrossCursor);
            view->setCursor(Qt::CrossCursor);
        }
    };
    connect(select,&QAction::toggled,this,cursor);
    bar->addSeparator();
    apply=bar->addAction(silk("accept"),"Apply surface to selected tiles",this,[this]{commit(selected);});
    focus=bar->addAction(silk("map_magnify"),"Frame selected tiles",this,[this]{view->focusRoute();});
    bar->addAction(silk("arrow_out"),"Fit overhead map",this,[this]{
        if (draw->isChecked() && !extent.isEmpty()) drawExtent=extent.adjusted(-2,-2,2,2);
        zoom=1;
        pan={};
        map->update();
    });
    bar->addSeparator();
    auto linked=bar->addAction(silk("shape_square_link"),"Show linked polygons instead of tile footprints");
    linked->setCheckable(true);
    connect(linked,&QAction::toggled,this,[this](bool checked){
        polygons=checked;
        filterLayers();
    });
    column->addWidget(bar);
    layers=new QComboBox;
    layers->setToolTip("Top uses the last square in each stack. Numbered layers follow map order.");
    column->addWidget(layers);
    setupDraw(column);
    map=new QWidget;
    map->setFocusPolicy(Qt::ClickFocus);
    map->setMouseTracking(true);
    map->setMinimumSize(unit*11,unit*9);
    map->installEventFilter(this);
    column->addWidget(map,3);
    details=new QLabel;
    details->setMargin(style()->pixelMetric(QStyle::PM_DefaultFrameWidth)*3);
    column->addWidget(details);
    legend=new QTreeWidget;
    legend->setRootIsDecorated(false);
    legend->setColumnCount(2);
    legend->setUniformRowHeights(true);
    legend->setHeaderLabels({"Surface","Tiles"});
    legend->header()->setStretchLastSection(false);
    legend->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    legend->header()->setSectionResizeMode(1,QHeaderView::ResizeToContents);
    legend->setEditTriggers(QAbstractItemView::NoEditTriggers);
    legend->setIconSize({unit,unit});
    for (auto& s:surfaces) {
        QPixmap chip(unit,unit);
        chip.fill(s.color);
        auto item=new QTreeWidgetItem(legend,{s.label});
        item->setIcon(0,QIcon(chip));
        item->setTextAlignment(1,Qt::AlignRight|Qt::AlignVCenter);
        item->setToolTip(0,"Click to paint. Double-click to select all matching tiles.");
    }
    legend->setCurrentItem(legend->topLevelItem(0));
    column->addWidget(legend,3);
    summary=new QLabel;
    summary->setMargin(details->margin());
    column->addWidget(summary);
    connect(legend,&QTreeWidget::itemClicked,this,[this]{
        if (!fill->isChecked() && !draw->isChecked()) paint->setChecked(true);
    });
    connect(legend,&QTreeWidget::itemDoubleClicked,this,[this]{
        select->setChecked(true);
        std::set<int> hits;
        for (auto& [i,t]:tiles) if (category(t.flags)==brush()) hits.insert(i);
        selectTiles(hits,{});
    });
    connect(layers,&QComboBox::currentIndexChanged,this,[this]{filterLayers();});
}

int GridEditor::brush() const {return legend->indexOfTopLevelItem(legend->currentItem());}

void GridEditor::activate(bool enabled) {
    cancel();
    if (enabled) {
        view->installEventFilter(this);
        view->setMouseTracking(true);
        select->setChecked(true);
        zoom=1;
        pan={};
    } else {
        view->removeEventFilter(this);
        view->setMouseTracking(false);
        view->unsetCursor();
    }
    view->gridEditor=enabled?this:nullptr;
    view->update();
}

void GridEditor::sync(const std::vector<int>& indices) {
    selected={indices.begin(),indices.end()};
    std::map<int,int> counts;
    int depth=0;
    for (auto& obj:doc.objects) if (obj.type=="GridSquare")
        depth=std::max(depth,++counts[obj.parent]);
    if (layers->count()!=depth+1) {
        QSignalBlocker block(layers);
        auto index=layers->currentIndex();
        layers->clear();
        layers->addItem(silk("layers"),"Top layer");
        for (int i=1;i<=depth;i++) layers->addItem(silk("shape_square"),tr("Layer %1").arg(i));
        if (index>=0 && index<=depth) layers->setCurrentIndex(index);
    }
    filterLayers();
}

void GridEditor::filterLayers() {
    cancel();
    tiles.clear();
    occupied.clear();
    projected.clear();
    overhead.clear();
    extent={};
    std::map<int,const Object*> stacks;
    std::map<int,int> counts,order;
    for (auto& o:doc.objects) {
        if (o.type=="GridStack") stacks[o.id]=&o;
        if (o.type=="GridSquare") ++counts[o.parent];
    }
    std::vector<int> totals(surfaces.size());
    const auto& mesh=view->mesh();
    int n=0;
    for (int i=0;i<int(doc.objects.size());i++) {
        auto& o=doc.objects[i];
        if (o.type!="GridSquare" || !stacks.contains(o.parent)) continue;
        const auto& fields=stacks.at(o.parent)->properties;
        int x=int(std::stod(fields.at("TileX"))),z=int(std::stod(fields.at("TileZ")));
        extent|=QRect(x,-z,1,1);
        occupied.emplace(x,z);
        int layer=++order[o.parent],count=counts[o.parent];
        if (layer!=(layers->currentIndex()?layers->currentIndex():count)) continue;
        const auto& f=o.properties;
        Tile tile{i,x,z,layer,count,unsigned(std::stoul(f.at("Flags"))),{},0};
        float offset=f.contains("HeightOffset")?std::stof(f.at("HeightOffset")):0;
        auto append=[&](size_t id){tile.corners.push_back(mesh.vertices.at(id));};
        if (f.contains("Surface")) {
            auto& face=mesh.faces.at(std::stoul(f.at("Surface")));
            for (int j=0;j<face.count;j++) append(face.corners[face.count==4?quadLoop[j]:j].vertex);
        } else for (int j:quadLoop) append(std::stoul(f.at("Vertex"+std::to_string(j))));
        auto& c=tile.corners;
        // runtime/grid.lua repeats the last vertex on triangles. Keep the
        // stack address independent from the linked polygon's footprint.
        tile.height=std::floor((c[0].y+c[1].y+c[2].y+c.back().y)/4)+offset;
        if (polygons) {
            for (auto& p:c) p.y+=offset;
        } else {
            float a=x*256.f,b=z*256.f,y=tile.height;
            c={{a,y,b+256},{a+256,y,b+256},{a+256,y,b},{a,y,b}};
        }
        ++totals[category(tile.flags)];
        n+=selected.contains(i);
        tiles.emplace(i,std::move(tile));
    }
    for (int i=0;i<int(totals.size());i++) legend->topLevelItem(i)->setText(1,QString::number(totals[i]));
    apply->setEnabled(n>0);
    focus->setEnabled(n>0);
    summary->setText(tr("%1 selected    %2 tiles").arg(n).arg(tiles.size()));
    if (draw->isChecked()) updateTargets();
    describe(-1);
    repaintBoth();
}

void GridEditor::commit(const std::set<int>& indices) {
    entities::Objects edits;
    if (brush()<0) return;
    for (int i:indices) if (tiles.contains(i)) {
        auto flags=tiles.at(i).flags;
        auto next=(flags&~landingMask)|surfaces[brush()].bits;
        if (flags==next) continue;
        auto& copy=edits.emplace(i,doc.objects.at(i)).first->second;
        copy.properties["Flags"]=std::to_string(next);
    }
    if (!edits.empty()) view->changed(std::move(edits));
}
