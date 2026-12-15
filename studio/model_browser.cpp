#include "viewport.h"
#include "model_preview.h"
#include "asset_grid.h"
#include "icons.h"
#include <cmath>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
QString pathOf(QListWidgetItem* item) {
    return item?item->data(Qt::UserRole).toString():QString();
}

class ModelBrowser final : public QDialog {
    ModelLibrary& library;
    ModelPreview preview;
    QListWidget* list=assetGrid(this);
    QComboBox* folder=new QComboBox(this);
    QLineEdit* search=new QLineEdit(this);
    QLabel* image=new QLabel(this);
    QLabel* path=new QLabel(this);
    QComboBox* clips=new QComboBox(this);
    QSlider* turn=new QSlider(Qt::Horizontal,this);
    QSlider* tilt=new QSlider(Qt::Vertical,this);
    QDialogButtonBox* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,this);
    QElapsedTimer clock;
    QTimer timer;
    QString selected;
    int side=list->iconSize().width();

    void filter() {
        auto query=search->text().trimmed();
        for (int i=0;i<list->count();++i) {
            auto item=list->item(i);
            auto name=pathOf(item);
            item->setHidden(!name.contains(query,Qt::CaseInsensitive) ||
                (folder->currentIndex()>0 && folder->currentText()!=QFileInfo(name).path()));
        }
        if (list->currentItem() && list->currentItem()->isHidden()) list->setCurrentItem(nullptr);
    }
    void draw() {
        if (selected.isEmpty()) return;
        try {
            auto tick=int(clock.elapsed()*30/1000);
            image->setPixmap(preview.draw(selected,clips->currentData().toString(),tick,image->width(),
                                          turn->value(),tilt->value()));
            buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
        } catch (const std::exception& ex) {
            timer.stop();
            image->setText(QString::fromUtf8(ex.what()));
            buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
        }
    }
    void select(QListWidgetItem* item) {
        timer.stop();
        buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
        selected=pathOf(item);
        path->setText(selected);
        image->clear();
        QSignalBlocker block(clips);
        clips->clear();
        clips->setEnabled(false);
        turn->setEnabled(!selected.isEmpty());
        tilt->setEnabled(!selected.isEmpty());
        if (!item) return;
        try {
            const auto& model=library.get(selected.toStdString());
            clips->addItem(tr("(Default)"),QString());
            for (const auto& [key,range]:model.actions()) {
                auto name=QString::fromStdString(key);
                clips->addItem(name,name);
                clips->setItemData(clips->count()-1,tr("%1 poses").arg(range.second),Qt::ToolTipRole);
            }
            clips->setEnabled(clips->count()>1);
            clock.restart();
            timer.start();
            draw();
        } catch (const std::exception& ex) {image->setText(QString::fromUtf8(ex.what()));}
    }
    void reload(QString current) {
        list->clear();
        QSignalBlocker block(folder);
        auto group=folder->currentText();
        folder->clear();
        folder->addItem(tr("All folders"));
        QDir dir(QString::fromStdWString((library.directory()/"models").wstring()));
        QDirIterator files(dir.path(),{"*.fmd"},QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
        QStringList paths;
        while (files.hasNext()) paths<<dir.relativeFilePath(files.next());
        paths.sort(Qt::CaseInsensitive);
        QListWidgetItem* match=nullptr;
        for (const auto& name:paths) {
            QFileInfo info(name);
            if (folder->findText(info.path())<0) folder->addItem(info.path());
            auto item=new QListWidgetItem(info.fileName(),list);
            item->setData(Qt::UserRole,name);
            item->setToolTip(name);
            try {
                item->setIcon(QIcon(preview.draw(name,{},0,side,turn->value(),tilt->value())));
                if (name==current) match=item;
            } catch (const std::exception& ex) {
                item->setFlags(Qt::NoItemFlags);
                item->setToolTip(name+"\n"+QString::fromUtf8(ex.what()));
            }
        }
        folder->setCurrentIndex(std::max(0,folder->findText(group)));
        filter();
        if (match && match->isHidden()) match=nullptr;
        list->setCurrentItem(match);
        if (match) list->scrollToItem(match,QAbstractItemView::PositionAtCenter);
        else select(nullptr);
        if (paths.empty()) image->setText(tr("No .fmd files in %1").arg(dir.path()));
    }
public:
    ModelBrowser(QWidget* parent,ModelLibrary& models,const Frame& scene,QString current)
        :QDialog(parent),library(models),preview(models,scene,palette().color(QPalette::Base)) {
        setWindowTitle(tr("Model Browser"));
        setWindowIcon(objectIcon("MeshEntity"));
        auto layout=new QVBoxLayout(this);
        auto row=new QHBoxLayout;
        auto refresh=new QToolButton;
        refresh->setIcon(silk("arrow_refresh"));
        refresh->setToolTip(tr("Rescan model folders"));
        search->setPlaceholderText(tr("Search models"));
        search->setClearButtonEnabled(true);
        row->addWidget(folder,1);
        row->addWidget(search,2);
        row->addWidget(refresh);
        layout->addLayout(row);
        auto body=new QHBoxLayout;
        body->addWidget(list,1);
        auto panel=new QVBoxLayout;
        image->setFixedSize(side*4,side*4);
        image->setAlignment(Qt::AlignCenter);
        image->setWordWrap(true);
        image->setTextFormat(Qt::PlainText);
        turn->setRange(-180,180);
        turn->setValue(int(std::remainder(scene.camera.yaw,360.f)));
        turn->setToolTip(tr("Rotate view"));
        tilt->setRange(-90,90);
        tilt->setValue(int(scene.camera.pitch));
        tilt->setToolTip(tr("Tilt view"));
        auto orbit=new QHBoxLayout;
        orbit->addWidget(image);
        orbit->addWidget(tilt);
        panel->addLayout(orbit);
        panel->addWidget(turn);
        panel->addWidget(new QLabel(tr("Preview animation")));
        panel->addWidget(clips);
        panel->addStretch();
        body->addLayout(panel);
        layout->addLayout(body,1);
        path->setTextFormat(Qt::PlainText);
        path->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(path);
        layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(folder,&QComboBox::currentIndexChanged,this,&ModelBrowser::filter);
        connect(search,&QLineEdit::textChanged,this,&ModelBrowser::filter);
        connect(refresh,&QToolButton::clicked,this,[this]{reload(selected);});
        connect(list,&QListWidget::currentItemChanged,this,&ModelBrowser::select);
        connect(list,&QListWidget::itemDoubleClicked,this,[this]{
            if (buttons->button(QDialogButtonBox::Ok)->isEnabled()) accept();
        });
        connect(clips,&QComboBox::currentIndexChanged,this,[this]{clock.restart();draw();});
        connect(turn,&QSlider::valueChanged,this,&ModelBrowser::draw);
        connect(tilt,&QSlider::valueChanged,this,&ModelBrowser::draw);
        timer.setTimerType(Qt::PreciseTimer);
        timer.setInterval(1000/30);
        connect(&timer,&QTimer::timeout,this,&ModelBrowser::draw);
        resize(list->gridSize().width()*6+image->width(),list->gridSize().height()*5+buttons->sizeHint().height());
        reload(current);
        search->setFocus();
    }
    QString choose() {return exec()==Accepted?selected:QString();}
};
}

QString Viewport::chooseModel(const QString& current) {
    try {return ModelBrowser(window(),*models,editFrame,current).choose();}
    catch (const std::exception& ex) {
        QMessageBox::warning(window(),tr("Model Browser"),QString::fromUtf8(ex.what()));
        return {};
    }
}
