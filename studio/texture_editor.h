#pragma once
#include "texture_sequence.h"
#include <QDialog>
#include <QElapsedTimer>
#include <QTimer>

class QLabel;
class QSlider;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class QTreeWidgetItem;

QPixmap texturePreview(const QImage&,QSize,const QPalette&);

class TextureEditor final : public QDialog {
    fs::path root,source;
    std::string original;
    QTreeWidget* frames;
    QSpinBox* ticks;
    QLabel *picture,*details,*position;
    QSlider* seek;
    QAction *play,*up,*down,*remove;
    QPushButton* overwrite;
    QTimer timer;
    QElapsedTimer clock;
    int origin=0,shown=-1;
    TextureSequence sequence;
    void insertFrame(int,const QString&,int);
    void choose(bool replace);
    void moveFrame(int);
    void retime();
    void selectFrame();
    void updateControls();
    void showTick(int);
    void saveSequence(bool copy);
    void editMask();
public:
    explicit TextureEditor(const QString&,QWidget*);
    bool openTexture(const QString&);
    QString saved;
    bool maskSaved=false;
};
