#include "studio.h"
#include "content_paths.h"
#include "icons.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
class LevelPicker final : public QDialog {
    QDir root;
    QTreeWidget levels;
    QLabel picture,title,info;
    QLineEdit filter;
    QDialogButtonBox buttons{QDialogButtonBox::Open|QDialogButtonBox::Cancel};

    QTreeWidgetItem* group(QString name) {
        auto row=new QTreeWidgetItem(&levels,{name});
        row->setIcon(0,silk("folder"));
        row->setFlags(Qt::ItemIsEnabled);
        row->setFirstColumnSpanned(true);
        row->setExpanded(true);
        return row;
    }
    void add(QTreeWidgetItem* parent,QString scene,QJsonObject entry) {
        const auto filename=QFileInfo(scene).fileName();
        if ((scene!=filename && scene!="maps/"+filename) ||
            !scene.endsWith(".ffs") ||
            !QFileInfo(root.filePath(scene)).isFile()) return;
        QString code=QFileInfo(entry["scene"].toString()).completeBaseName();
        auto name=entry["name"].toString(filename.chopped(4));
        auto row=new QTreeWidgetItem(parent,{name,code});
        row->setIcon(0,silk("map"));
        row->setText(2,scene);
        row->setData(0,Qt::UserRole,entry);
        row->setToolTip(0,scene);
    }
    void preview(QTreeWidgetItem* row) {
        bool valid=row && row->parent();
        buttons.button(QDialogButtonBox::Open)->setEnabled(valid);
        picture.clear();
        title.clear();
        info.clear();
        if (!valid) {
            if (!row) info.setText(tr("No matching levels"));
            return;
        }
        auto entry=row->data(0,Qt::UserRole).toJsonObject();
        auto image=[&](QString field){
            auto name=entry[field].toString();
            if (!name.startsWith("select/") || name.contains("..") || !name.endsWith(".png")) return QPixmap();
            return QPixmap(root.filePath("vram/"+name));
        };
        picture.setPixmap(image("preview"));
        title.setPixmap(image("title"));
        info.setText(row->text(2)+tr("\n%L1 faces").arg(entry["faces"].toInt()));
    }
    void search(QString key) {
        QTreeWidgetItem* first=nullptr;
        for (int i=0;i<levels.topLevelItemCount();++i) {
            auto category=levels.topLevelItem(i);
            int visible=0;
            for (int j=0;j<category->childCount();++j) {
                auto row=category->child(j);
                bool match=(row->text(0)+" "+row->text(1)+" "+row->text(2)).contains(key,Qt::CaseInsensitive);
                row->setHidden(!match);
                if (match) {
                    ++visible;
                    if (!first) first=row;
                }
            }
            category->setHidden(!visible);
            if (visible) category->setExpanded(true);
        }
        levels.setCurrentItem(first);
        preview(first);
    }
public:
    LevelPicker(QWidget* parent,QDir dir,QJsonObject project):QDialog(parent),root(dir) {
        setWindowTitle(tr("Open Frogger Level"));
        setWindowIcon(silk("map"));
        auto layout=new QVBoxLayout(this);
        filter.setPlaceholderText(tr("Find by level name or map code"));
        filter.setClearButtonEnabled(true);
        layout->addWidget(&filter);
        auto content=new QHBoxLayout;
        layout->addLayout(content,1);
        levels.setHeaderLabels({tr("Level"),tr("Map"),tr("File")});
        levels.hideColumn(2);
        levels.header()->setStretchLastSection(false);
        levels.header()->setSectionResizeMode(0,QHeaderView::Stretch);
        levels.header()->setSectionResizeMode(1,QHeaderView::ResizeToContents);
        levels.setMinimumWidth(fontMetrics().horizontalAdvance("Frogger Goes Skiing    SUB3")+96);
        content->addWidget(&levels,1);
        auto side=new QVBoxLayout;
        content->addLayout(side);
        auto art=new QWidget;
        auto palette=art->palette();
        palette.setColor(QPalette::Window,Qt::black);
        art->setPalette(palette);
        art->setAutoFillBackground(true);
        auto images=new QVBoxLayout(art);
        for (auto label:{&picture,&title}) {
            label->setAlignment(Qt::AlignCenter);
            images->addWidget(label);
        }
        picture.setMinimumSize(126,126);
        title.setMinimumSize(192,14);
        side->addWidget(art);
        info.setAlignment(Qt::AlignCenter);
        info.setTextFormat(Qt::PlainText);
        side->addWidget(&info);
        side->addStretch();
        layout->addWidget(&buttons);
        auto playable=group(tr("Playable levels"));
        QHash<QString,QJsonObject> maps;
        for (auto value:project["levels"].toArray()) {
            auto entry=value.toObject();
            auto scene=entry["scene"].toString();
            maps.insert(scene,entry);
        }
        auto sources=project["playableSources"].toObject();
        auto scenes=project["playable"].toArray();
        if (scenes.isEmpty()) scenes.append(project["startup"]);
        for (auto value:scenes) {
            auto scene=value.toString();
            add(playable,scene,maps.value(sources[scene].toString(scene)));
        }
        connect(&levels,&QTreeWidget::currentItemChanged,this,&LevelPicker::preview);
        connect(&levels,&QTreeWidget::itemActivated,this,[this](QTreeWidgetItem* row){if(row->parent()) accept();});
        connect(&filter,&QLineEdit::textChanged,this,&LevelPicker::search);
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        search({});
        resize(sizeHint().width(),fontMetrics().height()*26);
        filter.setFocus();
    }
    QString selected() const {
        auto item=levels.currentItem();
        return item && item->parent()?root.filePath(item->text(2)):QString();
    }
};
}

QStringList Studio::linkedLevels() const {
    if (file.isEmpty()) return {};
    const QDir dir=QFileInfo(file).absoluteDir();
    return dir.entryList({"*.ffs"},QDir::Files|QDir::NoSymLinks,QDir::Name|QDir::IgnoreCase);
}

void Studio::openLevel() {
    QDir dir(projectDirectory(file));
    if (!dir.exists("project.json"))
        dir=QDir(projectDirectory(QSettings().value("installedStartup").toString()));
    if (!dir.exists("project.json")) {
        auto path=QFileDialog::getExistingDirectory(this,tr("Choose Frogger content folder"));
        if (path.isEmpty()) return;
        dir=QDir(projectDirectory(QDir(path).filePath("project.json")));
    }
    QFile manifest(dir.filePath("project.json"));
    QJsonObject project;
    if (manifest.open(QIODevice::ReadOnly)) project=QJsonDocument::fromJson(manifest.readAll()).object();
    if (project["levels"].toArray().isEmpty()) {
        QMessageBox::warning(this,tr("Open Frogger Level"),tr("This folder has no imported level list."));
        return;
    }
    LevelPicker picker(this,dir,project);
    if (picker.exec()==QDialog::Accepted && !picker.selected().isEmpty() && confirmClose())
        load(picker.selected());
}
