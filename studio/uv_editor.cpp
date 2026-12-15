#include "uv_editor.h"
#include "uv_canvas.h"
#include "texture_sequence.h"
#include "icons.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QSpinBox>
#include <QStyle>
#include <QToolBar>
#include <QVBoxLayout>

bool editUVs(QWidget* parent,const fs::path& root,Geometry& mesh,const std::set<int>& selection) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Texture Coordinates");
    dialog.setWindowIcon(silk("shape_square_edit"));
    auto layout=new QVBoxLayout(&dialog);
    auto faces=new QComboBox;
    std::vector<Face> draft;
    for (int i:selection) {
        const auto& f=mesh.faces.at(i);
        draft.push_back(f);
        faces->addItem(QString("Face %1    %2    %3").arg(i).arg(QString::fromStdString(f.kind),
            QString::fromStdString(f.material)));
    }
    layout->addWidget(faces);
    auto bar=new QToolBar;
    int unit=dialog.style()->pixelMetric(QStyle::PM_SmallIconSize);
    bar->setIconSize({unit,unit});
    layout->addWidget(bar);
    auto all=new QCheckBox("Transform all selected faces",&dialog);
    auto frame=new QComboBox;
    auto canvas=new UVCanvas;
    layout->addWidget(canvas,1);
    layout->addWidget(frame);
    auto row=new QHBoxLayout;
    layout->addLayout(row);
    auto corner=new QComboBox;
    row->addWidget(corner);
    auto u=new QSpinBox;
    auto v=new QSpinBox;
    for (auto spin:{u,v}) {
        row->addWidget(new QLabel(spin==u?"U":"V"));
        spin->setRange(0,255);
        row->addWidget(spin,1);
    }
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);

    canvas->changed=[=]{
        QSignalBlocker a(corner),b(u),c(v);
        corner->setCurrentIndex(canvas->current);
        auto& uv=canvas->face->corners[canvas->current];
        u->setValue(int(uv.u));
        v->setValue(int(uv.v));
        canvas->update();
    };
    QObject::connect(corner,&QComboBox::currentIndexChanged,&dialog,[=](int i){
        canvas->current=i;
        canvas->changed();
    });
    for (auto spin:{u,v}) QObject::connect(spin,&QSpinBox::valueChanged,&dialog,[=]{
        auto& uv=canvas->face->corners[canvas->current];
        uv.u=u->value();
        uv.v=v->value();
        canvas->update();
    });
    auto transform=[&](const char* icon,const char* title,auto apply){
        bar->addAction(silk(icon),title,&dialog,[&,apply]{
            for (auto& f:draft) if (all->isChecked() || &f==canvas->face)
                for (int i=0;i<f.count;i++) apply(f.corners[i],i);
            canvas->changed();
        });
    };
    transform("arrow_rotate_anticlockwise","Rotate UVs left",[](Corner& c,int){
        std::swap(c.u,c.v); c.v=255-c.v;
    });
    transform("arrow_rotate_clockwise","Rotate UVs right",[](Corner& c,int){
        std::swap(c.u,c.v); c.u=255-c.u;
    });
    transform("shape_flip_horizontal","Flip horizontally",[](Corner& c,int){c.u=255-c.u;});
    transform("shape_flip_vertical","Flip vertically",[](Corner& c,int){c.v=255-c.v;});
    transform("shape_square","Fit to texture",[](Corner& c,int i){
        c.u=i&1?255:0; c.v=i&2?255:0;
    });
    if (selection.size()>1) {
        bar->addSeparator();
        bar->addWidget(all);
    } else all->hide();
    auto showFrame=[=]{canvas->setImage(QImage(frame->currentData().toString()));};
    QObject::connect(frame,&QComboBox::currentIndexChanged,&dialog,showFrame);
    auto select=[&](int i){
        QSignalBlocker a(corner),b(frame);
        canvas->face=&draft[i];
        canvas->current=0;
        corner->clear();
        for (int j=0;j<draft[i].count;j++) corner->addItem(QString("UV %1").arg(j));
        frame->clear();
        try {
            auto seq=TextureSequence::read(root,QString::fromStdString(draft[i].material).toStdWString());
            for (auto& item:seq.frames)
                frame->addItem(QString("Frame %1    %2").arg(frame->count()+1)
                    .arg(QString::fromStdWString(item.path.filename().wstring())),
                    QString::fromStdWString(item.path.wstring()));
        } catch (const std::exception& e) {
            frame->addItem(QString::fromUtf8(e.what()));
        }
        frame->setVisible(frame->count()>1 || !frame->currentData().isValid());
        showFrame();
        canvas->changed();
    };
    QObject::connect(faces,&QComboBox::currentIndexChanged,&dialog,select);
    select(0);
    dialog.resize(26*unit,34*unit);
    if (dialog.exec()!=QDialog::Accepted) return false;
    size_t index=0;
    for (int i:selection) mesh.faces.at(i).corners=draft[index++].corners;
    return true;
}
