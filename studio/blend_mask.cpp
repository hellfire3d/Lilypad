#include "texture_editor.h"
#include "mask_file.h"
#include "png_flags.h"
#include "icons.h"
#include "ImageManager.h"
#include "CommandIds.h"
#include <QActionGroup>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QToolBar>
#include <QTreeWidget>
#include <QUndoStack>
#include <QVBoxLayout>
#include <cmath>

namespace {
class Stroke final : public QUndoCommand {
    std::string& current;
    std::string previous;
    bool first=true;
public:
    Stroke(std::string& bits,std::string before):current(bits),previous(std::move(before)) {}
    void undo() override {current.swap(previous);}
    void redo() override {if (!first) undo();first=false;}
};

class MaskCanvas final : public QWidget {
    MaskFile& file;
    QLabel& counts;
    int scale;
    std::string before;
    QPoint last;
    QPixmap preview;
    void mark(int x,int y) {
        if (!qAlpha(file.image.pixel(x,y))) return;
        size_t i=size_t(y)*file.image.width()+x;
        auto bit=1u<<(i%8);
        auto& byte=file.bits[i/8];
        byte=char(blend ? byte|bit : byte&~bit);
    }
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button()!=Qt::LeftButton) return;
        auto point=event->position().toPoint();
        last={point.x()/scale,point.y()/scale};
        if (!file.image.rect().contains(last)) return;
        before=file.bits;
        if (event->modifiers()&Qt::ShiftModifier) {
            QRgb color=file.image.pixel(last);
            for (int y=0;y<file.image.height();++y) for (int x=0;x<file.image.width();++x)
                if (file.image.pixel(x,y)==color) mark(x,y);
        } else mark(last.x(),last.y());
        refresh();
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (before.empty() || event->modifiers()&Qt::ShiftModifier) return;
        auto p=event->position().toPoint();
        if (!rect().contains(p)) return;
        QPoint next(p.x()/scale,p.y()/scale);
        auto d=next-last;
        int length=std::max(std::abs(d.x()),std::abs(d.y()));
        if (!length) return;
        for (int i=1;i<=length;++i) {
            auto point=last+d*(double(i)/length);
            mark(point.x(),point.y());
        }
        last=next;
        refresh();
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button()!=Qt::LeftButton || before.empty()) return;
        if (before!=file.bits) history.push(new Stroke(file.bits,std::move(before)));
        before.clear();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.drawPixmap(0,0,preview);
    }
public:
    QUndoStack history;
    bool blend=true,overlay=true;
    MaskCanvas(MaskFile& data,QLabel& label):file(data),counts(label) {
        history.setUndoLimit(int(std::min<size_t>(32,32*1024*1024/file.bits.size())));
        int side=style()->pixelMetric(QStyle::PM_LargeIconSize)*12;
        scale=std::max(1,side/std::max(file.image.width(),file.image.height()));
        setFixedSize(file.image.size()*scale);
        setCursor(Qt::CrossCursor);
        connect(&history,&QUndoStack::indexChanged,this,[this]{refresh();});
        refresh();
    }
    void refresh() {
        QImage view=file.image;
        int clear=0,solid=0,blended=0;
        auto tint=palette().highlight().color();
        for (int y=0;y<view.height();++y) for (int x=0;x<view.width();++x) {
            auto pixel=view.pixel(x,y);
            if (!qAlpha(pixel)) {++clear;continue;}
            if (!blendPixel(file.bits,size_t(y)*view.width()+x)) {++solid;continue;}
            ++blended;
            if (overlay) view.setPixel(x,y,qRgba((qRed(pixel)+tint.red())/2,
                (qGreen(pixel)+tint.green())/2,(qBlue(pixel)+tint.blue())/2,qAlpha(pixel)));
        }
        counts.setText(tr("%1 solid     %2 blend     %3 clear").arg(solid).arg(blended).arg(clear));
        preview=texturePreview(view,size(),palette());
        update();
    }
};
}

void TextureEditor::editMask() {
    play->setChecked(false);
    if (shown<0) return;
    try {
        auto path=sequence.frames.at(shown).path;
        MaskFile file(path);
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Blend Mask — %1").arg(QString::fromStdWString(path.filename().wstring())));
        dialog.setWindowIcon(silk("layers"));
        auto layout=new QVBoxLayout(&dialog);
        auto bar=new QToolBar;
        auto counts=new QLabel;
        auto canvas=new MaskCanvas(file,*counts);
        auto group=new QActionGroup(bar);
        for (bool blend:{false,true}) {
            auto a=bar->addAction(silk(blend?"layers":"paintbrush"),blend?tr("Blend"):tr("Solid"));
            group->addAction(a);
            a->setCheckable(true);
            a->setChecked(blend);
            connect(a,&QAction::triggered,canvas,[canvas,blend]{canvas->blend=blend;});
        }
        bar->addSeparator();
        auto overlay=bar->addAction(silk("color_swatch"),tr("Highlight blend"));
        overlay->setCheckable(true);
        overlay->setChecked(true);
        connect(overlay,&QAction::toggled,canvas,[canvas](bool on){canvas->overlay=on;canvas->refresh();});
        bar->addSeparator();
        for (bool undo:{true,false}) {
            auto action=undo?canvas->history.createUndoAction(bar):canvas->history.createRedoAction(bar);
            action->setIcon(ImageManager::instance().icon(undo?ID_EDIT_UNDO:ID_EDIT_REDO));
            action->setShortcuts(undo?QKeySequence::Undo:QKeySequence::Redo);
            bar->addAction(action);
        }
        bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        bar->setIconSize(QSize(1,1)*style()->pixelMetric(QStyle::PM_SmallIconSize));
        layout->addWidget(bar);
        auto area=new QScrollArea;
        area->setWidget(canvas);
        area->setAlignment(Qt::AlignCenter);
        int side=bar->iconSize().height()*24;
        area->setMinimumSize(canvas->size().boundedTo({side,side})+QSize(2,2)*area->frameWidth());
        layout->addWidget(area,1);
        layout->addWidget(counts);
        layout->addWidget(new QLabel(tr("Drag to paint. Shift-click affects all pixels of the same color.\n"
                                         "Opaque faces ignore the mask. Saving updates this shared PNG.")));
        auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        auto save=buttons->button(QDialogButtonBox::Save);
        save->setIcon(silk("disk"));
        save->setEnabled(false);
        connect(&canvas->history,&QUndoStack::cleanChanged,save,[save](bool clean){save->setEnabled(!clean);});
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
            try {file.save();dialog.accept();}
            catch (const std::exception& ex) {QMessageBox::warning(&dialog,tr("Blend Mask"),QString::fromUtf8(ex.what()));}
        });
        layout->addWidget(buttons);
        if (dialog.exec()) maskSaved=true;
    } catch (const std::exception& ex) {
        QMessageBox::warning(this,tr("Blend Mask"),QString::fromUtf8(ex.what()));
    }
}
