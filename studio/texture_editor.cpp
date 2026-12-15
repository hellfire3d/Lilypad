#include "texture_editor.h"
#include "icons.h"
#include <QApplication>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

QPixmap texturePreview(const QImage& image,QSize bounds,const QPalette& palette) {
    auto scaled=image.scaled(bounds,Qt::KeepAspectRatio,Qt::FastTransformation);
    QPixmap result(scaled.size());
    result.fill(palette.base().color());
    QPainter painter(&result);
    if (image.hasAlphaChannel()) {
        int side=std::max(1,QApplication::style()->pixelMetric(QStyle::PM_SmallIconSize)/2);
        for (int y=0;y<scaled.height();y+=side)
            for (int x=(y/side%2)*side;x<scaled.width();x+=side*2)
                painter.fillRect(x,y,side,side,palette.mid());
    }
    painter.drawImage(0,0,scaled);
    return result;
}

TextureEditor::TextureEditor(const QString& directory,QWidget* parent)
    : QDialog(parent),root(fs::canonical(directory.toStdWString())) {
    setWindowIcon(silk("film_edit"));
    auto column=new QVBoxLayout(this);
    auto bar=new QToolBar;
    int unit=style()->pixelMetric(QStyle::PM_SmallIconSize);
    bar->setIconSize({unit,unit});
    column->addWidget(bar);
    bar->addAction(silk("picture_add"),tr("Add PNGs"),this,[this]{choose(false);});
    bar->addAction(silk("picture_edit"),tr("Replace frame"),this,[this]{choose(true);});
    bar->addAction(silk("page_copy"),tr("Duplicate frame"),this,[this]{
        insertFrame(frames->currentIndex().row()+1,frames->currentItem()->text(0),ticks->value());
    });
    remove=bar->addAction(silk("picture_delete"),tr("Remove frame"),this,[this]{
        int row=frames->currentIndex().row();
        QSignalBlocker block(frames);
        delete frames->takeTopLevelItem(row);
        frames->setCurrentItem(frames->topLevelItem(std::min(row,frames->topLevelItemCount()-1)));
        retime();
    });
    bar->addSeparator();
    up=bar->addAction(silk("arrow_up"),tr("Move up"),this,[this]{moveFrame(-1);});
    down=bar->addAction(silk("arrow_down"),tr("Move down"),this,[this]{moveFrame(1);});
    bar->addSeparator();
    bar->addWidget(new QLabel(tr("  Ticks  ")));
    ticks=new QSpinBox;
    ticks->setRange(1,1000000000);
    bar->addWidget(ticks);
    auto row=new QHBoxLayout;
    column->addLayout(row,1);
    frames=new QTreeWidget;
    frames->setHeaderLabels({tr("PNG in vram"),tr("Start"),tr("Ticks")});
    frames->setRootIsDecorated(false);
    frames->setAlternatingRowColors(true);
    frames->header()->setStretchLastSection(false);
    for (int i=0;i<3;++i)
        frames->header()->setSectionResizeMode(i,i?QHeaderView::ResizeToContents:QHeaderView::Stretch);
    frames->setMinimumWidth(fontMetrics().horizontalAdvance("swp/img1410.png     Start    Ticks     "));
    row->addWidget(frames,1);
    auto preview=new QVBoxLayout;
    row->addLayout(preview);
    picture=new QLabel;
    picture->setAlignment(Qt::AlignCenter);
    picture->setMinimumSize(unit*14,unit*14);
    preview->addWidget(picture,1);
    details=new QLabel;
    details->setTextFormat(Qt::PlainText);
    details->setAlignment(Qt::AlignCenter);
    preview->addWidget(details);
    auto mask=new QPushButton(silk("layers"),tr("Edit Blend Mask..."));
    preview->addWidget(mask);
    connect(mask,&QPushButton::clicked,this,&TextureEditor::editMask);
    auto timeline=new QHBoxLayout;
    column->addLayout(timeline);
    auto controls=new QToolBar;
    controls->setIconSize({unit,unit});
    play=controls->addAction(silk("control_play"),tr("Play"));
    play->setCheckable(true);
    timeline->addWidget(controls);
    seek=new QSlider(Qt::Horizontal);
    timeline->addWidget(seek,1);
    position=new QLabel;
    timeline->addWidget(position);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
    overwrite=buttons->addButton(QDialogButtonBox::Save);
    overwrite->setIcon(silk("disk"));
    auto copy=buttons->addButton(tr("Save As..."),QDialogButtonBox::ActionRole);
    copy->setIcon(silk("film_save"));
    column->addWidget(buttons);
    connect(overwrite,&QPushButton::clicked,this,[this]{saveSequence(false);});
    connect(copy,&QPushButton::clicked,this,[this]{saveSequence(true);});
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(frames,&QTreeWidget::currentItemChanged,this,&TextureEditor::selectFrame);
    connect(frames,&QTreeWidget::itemPressed,this,[this]{play->setChecked(false);});
    connect(frames,&QTreeWidget::itemDoubleClicked,this,[this]{choose(true);});
    connect(ticks,&QSpinBox::valueChanged,this,[this](int n){
        frames->currentItem()->setText(2,QString::number(n));
        retime();
    });
    connect(seek,&QSlider::sliderPressed,this,[this]{play->setChecked(false);});
    connect(seek,&QSlider::valueChanged,this,&TextureEditor::showTick);
    connect(play,&QAction::toggled,this,[this](bool running){
        play->setIcon(silk(running?"control_pause":"control_play"));
        play->setText(running?tr("Pause"):tr("Play"));
        if (!running) {timer.stop();return;}
        origin=seek->value();
        clock.start();
        timer.start(1000/30);
    });
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer,&QTimer::timeout,this,[this]{
        seek->setValue(int((origin+clock.elapsed()*30/1000)%sequence.duration));
    });
}

void TextureEditor::showTick(int t) {
    position->setText(tr("Tick %1 / %2").arg(t).arg(sequence.duration-1));
    auto idx=int(sequence.index(t));
    if (idx==shown) return;
    shown=idx;
    QSignalBlocker block(frames);
    auto item=frames->topLevelItem(idx);
    frames->setCurrentItem(item);
    updateControls();
    // Cache the scaled preview and pixel counts across playback loops.
    if (!item->data(0,Qt::UserRole).isValid()) {
        QImage image(QString::fromStdWString(sequence.frames[idx].path.wstring()));
        if (image.isNull()) {
            picture->clear();
            details->setText(tr("Cannot read PNG"));
            play->setChecked(false);
            return;
        }
        int clear=0,black=0;
        for (int y=0;y<image.height();++y) for (int x=0;x<image.width();++x) {
            auto pixel=image.pixel(x,y);
            if (!qAlpha(pixel)) ++clear;
            if (pixel==qRgb(0,0,0)) ++black;
        }
        item->setData(0,Qt::UserRole,texturePreview(image,picture->minimumSize(),palette()));
        item->setData(0,Qt::UserRole+1,tr("%1 × %2\n%3 clear   %4 black (alpha 255)")
            .arg(image.width()).arg(image.height()).arg(clear).arg(black));
    }
    picture->setPixmap(item->data(0,Qt::UserRole).value<QPixmap>());
    details->setText(tr("Frame %1 of %2   %3").arg(idx+1).arg(sequence.frames.size())
        .arg(item->data(0,Qt::UserRole+1).toString()));
}
