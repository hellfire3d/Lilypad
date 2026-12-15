#include "material_browser.h"
#include "content_paths.h"
#include "asset_grid.h"
#include "texture_editor.h"
#include <QMenu>
#include <QMessageBox>
#include "icons.h"
#include <QComboBox>
#include <QDirIterator>
#include <QDoubleSpinBox>
#include <QImage>
#include <QLineEdit>
#include <QStyle>
#include <QListWidget>
#include <QToolButton>
#include <QVBoxLayout>

MaterialBrowser::MaterialBrowser() {
    auto layout=new QVBoxLayout(this);
    auto row=new QHBoxLayout;
    folder=new QComboBox;
    kind=new QComboBox;
    kind->addItems({"All files","PNG","Animation"});
    auto refresh=new QToolButton;
    refresh->setIcon(silk("arrow_refresh"));
    refresh->setToolTip("Reload materials");
    row->addWidget(folder,1);
    row->addWidget(kind);
    auto add=new QToolButton;
    add->setIcon(silk("film_add"));
    add->setToolTip(tr("New animation from PNG files"));
    connect(add,&QToolButton::clicked,this,[this]{editTexture(nullptr);});
    row->addWidget(add);
    row->addWidget(refresh);
    layout->addLayout(row);
    search=new QLineEdit;
    search->setPlaceholderText("Search materials");
    search->setClearButtonEnabled(true);
    layout->addWidget(search);
    list=assetGrid(this);
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(list,&QWidget::customContextMenuRequested,this,[this](QPoint p){
        auto item=list->itemAt(p);
        if (!item || !(item->flags()&Qt::ItemIsEnabled)) return;
        auto path=item->data(Qt::UserRole).toString();
        QMenu menu(this);
        bool anim=path.endsWith(".anim");
        menu.addAction(silk(anim?"film_edit":"picture"),anim?tr("Edit Animation..."):tr("Inspect PNG..."),
                       this,[this,item]{editTexture(item);});
        menu.exec(list->viewport()->mapToGlobal(p));
    });
    layout->addWidget(list,1);
    mode=new QComboBox;
    mode->addItems({"Selected faces","All connected faces","Faces within radius"});
    layout->addWidget(mode);
    radius=new QDoubleSpinBox;
    radius->setPrefix("Radius  ");
    radius->setRange(1,1000000);
    radius->setValue(256);
    radius->hide();
    layout->addWidget(radius);
    connect(mode,&QComboBox::currentIndexChanged,this,[this](int i){radius->setVisible(i==2);});
    connect(refresh,&QToolButton::clicked,this,[this]{
        reload();
        if (refreshed) refreshed();
    });
    connect(folder,&QComboBox::currentIndexChanged,this,&MaterialBrowser::filter);
    connect(kind,&QComboBox::currentIndexChanged,this,&MaterialBrowser::filter);
    connect(search,&QLineEdit::textChanged,this,&MaterialBrowser::filter);
    connect(list,&QListWidget::itemClicked,this,[this](QListWidgetItem* item){
        if (apply && item->flags().testFlag(Qt::ItemIsEnabled))
            apply(item->data(Qt::UserRole).toString(),mode->currentIndex(),radius->value());
    });
    connect(&timer,&QTimer::timeout,this,&MaterialBrowser::animate);
    timer.setTimerType(Qt::PreciseTimer);
    clock.start();
}

void MaterialBrowser::setLevel(const QString& file) {
    auto next=file.isEmpty()?QString():projectDirectory(file)+"/vram";
    if (directory==next) return;
    directory=next;
    animations.clear();
    list->clear();
    if (isVisible()) reload();
}
void MaterialBrowser::showEvent(QShowEvent*) {
    if (!list->count()) reload();
    timer.start(1000/30);
}
void MaterialBrowser::hideEvent(QHideEvent*) {timer.stop();}

void MaterialBrowser::reload() {
    animations.clear();
    list->clear();
    QSignalBlocker block(folder);
    auto previous=folder->currentText();
    folder->clear();
    folder->addItem("All folders");
    if (directory.isEmpty() || !QDir(directory).exists()) return;
    const auto root=fs::weakly_canonical(directory.toStdWString());
    QDirIterator files(directory,{"*.png","*.anim"},QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
    QStringList paths;
    QDir dir(directory);
    while (files.hasNext()) paths.append(dir.relativeFilePath(files.next()));
    paths.sort(Qt::CaseInsensitive);
    std::map<fs::path,QIcon> thumbnails;
    auto thumbnail=[&](const fs::path& file) {
        auto& icon=thumbnails[file];
        if (icon.isNull()) {
            QImage image(QString::fromStdWString(file.wstring()));
            if (image.isNull()) throw std::runtime_error("Cannot read preview");
            icon=QIcon(texturePreview(image,list->iconSize(),palette()));
        }
        return icon;
    };
    for (auto& path:paths) {
        auto group=QFileInfo(path).path();
        if (folder->findText(group)<0) folder->addItem(group);
        auto item=new QListWidgetItem(QFileInfo(path).fileName(),list);
        item->setData(Qt::UserRole,path);
        item->setToolTip(path);
        try {
            auto sequence=TextureSequence::read(root,path.toStdWString());
            std::vector<QIcon> icons;
            for (auto& frame:sequence.frames) icons.push_back(thumbnail(frame.path));
            item->setIcon(icons.front());
            if (icons.size()>1) animations.push_back({item,std::move(sequence),std::move(icons),0});
        } catch (const std::exception& ex) {
            item->setFlags(Qt::NoItemFlags);
            item->setToolTip(path+"\n"+QString::fromUtf8(ex.what()));
        }
    }
    folder->setCurrentIndex(std::max(0,folder->findText(previous)));
    filter();
}

void MaterialBrowser::filter() {
    auto query=search->text().trimmed();
    for (int i=0;i<list->count();++i) {
        auto item=list->item(i);
        auto path=item->data(Qt::UserRole).toString();
        item->setHidden(!path.contains(query,Qt::CaseInsensitive) ||
            (folder->currentIndex()>0 && folder->currentText()!=QFileInfo(path).path()) ||
            (kind->currentIndex()==1 && !path.endsWith(".png")) ||
            (kind->currentIndex()==2 && !path.endsWith(".anim")));
    }
}

void MaterialBrowser::editTexture(QListWidgetItem* item) {
    if (directory.isEmpty() || !QDir(directory).exists()) return;
    try {
        TextureEditor editor(directory,this);
        auto path=item?item->data(Qt::UserRole).toString():QString();
        if (!editor.openTexture(path)) return;
        if (!editor.exec() && !editor.maskSaved) return;
        reload();
        if (refreshed) refreshed();
        reveal(editor.saved.isEmpty()?path:editor.saved);
    } catch (const std::exception& e) {
        QMessageBox::warning(this,tr("Texture"),QString::fromUtf8(e.what()));
    }
}

bool MaterialBrowser::reveal(const QString& path) {
    for (int i=0;i<list->count();++i) {
        auto item=list->item(i);
        if (item->data(Qt::UserRole).toString()!=path) continue;
        if (item->isHidden()) {
            search->clear();
            kind->setCurrentIndex(0);
            folder->setCurrentIndex(folder->findText(QFileInfo(path).path()));
        }
        // Only itemClicked paints. Locating a face's material is read-only.
        list->setCurrentItem(item);
        list->scrollToItem(item,QAbstractItemView::PositionAtCenter);
        return true;
    }
    return false;
}

void MaterialBrowser::animate() {
    auto tick=clock.elapsed()*30/1000;
    for (auto& entry:animations) {
        if (entry.item->isHidden() || !list->visualItemRect(entry.item).intersects(list->viewport()->rect())) continue;
        int index=int(entry.timing.index(int(tick%entry.timing.duration)));
        if (index==entry.current) continue;
        entry.current=index;
        entry.item->setIcon(entry.icons[index]);
    }
}
