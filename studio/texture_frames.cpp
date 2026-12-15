#include "texture_editor.h"
#include <QAction>
#include <QFileDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSlider>
#include <QSpinBox>
#include <QTreeWidget>

namespace {
QString pathText(const fs::path& path) {return QString::fromStdWString(path.generic_wstring());}
fs::path inside(const fs::path& root,const fs::path& path) {
    auto rel=fs::weakly_canonical(path).lexically_relative(root);
    if (rel.empty() || *rel.begin()=="..") throw std::runtime_error("Choose a file inside vram.");
    return rel;
}
}

bool TextureEditor::openTexture(const QString& name) {
    setWindowTitle(name.isEmpty()?tr("New Animation"):tr("Texture — %1").arg(name));
    bool editing=name.endsWith(".anim");
    overwrite->setVisible(editing);
    if (name.isEmpty()) {
        choose(false);
        return frames->topLevelItemCount()>0;
    }
    auto timeline=TextureSequence::read(root,name.toStdWString());
    if (editing) {
        source=root/name.toStdWString();
        original=readFile(source);
    }
    QSignalBlocker block(frames);
    int previous=0;
    for (auto& frame:timeline.frames) {
        insertFrame(frames->topLevelItemCount(),pathText(inside(root,frame.path)),frame.end-previous);
        previous=frame.end;
    }
    frames->setCurrentItem(frames->topLevelItem(0));
    retime();
    return true;
}

void TextureEditor::insertFrame(int row,const QString& name,int duration) {
    if (duration>1000000000-sequence.duration) {
        QMessageBox::warning(this,tr("Animation"),tr("The sequence exceeds one billion ticks."));
        return;
    }
    bool batching=frames->signalsBlocked();
    QSignalBlocker block(frames);
    auto item=new QTreeWidgetItem(QStringList{name,{},QString::number(duration)});
    item->setToolTip(0,name);
    item->setIcon(0,QIcon(pathText(root/name.toStdWString())));
    frames->insertTopLevelItem(row,item);
    frames->setCurrentItem(item);
    if (!batching) retime();
}

void TextureEditor::choose(bool replace) {
    play->setChecked(false);
    auto row=frames->currentIndex().row();
    auto start=row<0?root:sequence.frames[row].path.parent_path();
    QFileDialog picker(this,replace?tr("Replace frame"):tr("Add frames"),pathText(start),tr("PNG images (*.png)"));
    picker.setFileMode(replace?QFileDialog::ExistingFile:QFileDialog::ExistingFiles);
    if (!picker.exec()) return;
    try {
        QStringList paths;
        for (const auto& file:picker.selectedFiles()) {
            auto path=inside(root,file.toStdWString());
            if (path.extension()!=".png" || QImage(file).isNull()) throw std::runtime_error("Choose a readable PNG.");
            paths.append(pathText(path));
        }
        if (replace) {
            auto item=frames->currentItem();
            item->setText(0,paths.front());
            item->setToolTip(0,paths.front());
            item->setIcon(0,QIcon(picker.selectedFiles().front()));
            item->setData(0,Qt::UserRole,{});
            retime();
        } else {
            if (paths.size()>1000000000-sequence.duration) throw std::runtime_error("Too many ticks.");
            QSignalBlocker block(frames);
            for (auto& path:paths) insertFrame(++row,path,1);
            retime();
        }
    } catch (const std::exception& ex) {
        QMessageBox::warning(this,tr("Animation"),QString::fromUtf8(ex.what()));
    }
}

void TextureEditor::moveFrame(int step) {
    int row=frames->currentIndex().row();
    QSignalBlocker block(frames);
    auto item=frames->takeTopLevelItem(row);
    frames->insertTopLevelItem(row+step,item);
    frames->setCurrentItem(item);
    retime();
}

void TextureEditor::retime() {
    sequence={};
    for (int i=0;i<frames->topLevelItemCount();++i) {
        auto item=frames->topLevelItem(i);
        item->setText(1,QString::number(sequence.duration));
        sequence.duration+=item->text(2).toInt();
        sequence.frames.push_back({sequence.duration,root/item->text(0).toStdWString()});
    }
    shown=-1;
    QSignalBlocker block(seek);
    seek->setRange(0,sequence.duration-1);
    play->setEnabled(sequence.frames.size()>1);
    selectFrame();
}

void TextureEditor::selectFrame() {
    if (!frames->currentItem()) return;
    play->setChecked(false);
    int start=frames->currentItem()->text(1).toInt();
    seek->setValue(start);
    showTick(start);
}

void TextureEditor::updateControls() {
    int row=frames->currentIndex().row();
    up->setEnabled(row>0);
    down->setEnabled(row+1<frames->topLevelItemCount());
    remove->setEnabled(frames->topLevelItemCount()>1);
    QSignalBlocker block(ticks);
    int duration=frames->currentItem()->text(2).toInt();
    ticks->setMaximum(1000000000-sequence.duration+duration);
    ticks->setValue(duration);
}

void TextureEditor::saveSequence(bool copy) {
    play->setChecked(false);
    try {
        auto path=source;
        if (copy) {
            auto folder=(source.empty()?sequence.frames.front().path:source).parent_path();
            QFileDialog dialog(this,tr("Save Animation As"),pathText(folder),tr("Animations (*.anim)"));
            dialog.setAcceptMode(QFileDialog::AcceptSave);
            dialog.setDefaultSuffix("anim");
            if (!dialog.exec()) return;
            path=dialog.selectedFiles().front().toStdWString();
        }
        auto name=inside(root,path);
        if (path.extension()!=".anim" || fs::is_symlink(path))
            throw std::runtime_error("Choose an .anim file inside vram.");
        if (path==source && readFile(path)!=original)
            throw std::runtime_error("This animation changed on disk. Reopen it or save a copy.");
        QByteArray data;
        int previous=0;
        for (auto& frame:sequence.frames) {
            auto file=inside(root,frame.path);
            if (!fs::is_regular_file(root/file)) throw std::runtime_error("A PNG frame is missing.");
            data+=pathText((root/file).lexically_relative(path.parent_path())).toUtf8()+','+
                  QByteArray::number(frame.end-previous)+'\n';
            previous=frame.end;
        }
        QSaveFile output(pathText(path));
        if (!output.open(QIODevice::WriteOnly) || output.write(data)!=data.size() || !output.commit())
            throw std::runtime_error(output.errorString().toStdString());
        saved=pathText(name);
        accept();
    } catch (const std::exception& ex) {
        QMessageBox::warning(this,tr("Save Animation"),QString::fromUtf8(ex.what()));
    }
}
