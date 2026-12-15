#include "texture_playback.h"
#include "viewport.h"
#include "icons.h"
#include <QElapsedTimer>
#include <QLineEdit>
#include <QSpinBox>
#include <QToolBar>

namespace {
struct TextureClock : QTimer {
    using QTimer::QTimer;
    QElapsedTimer elapsed;
    int origin=0;
};
}

void addTexturePlayback(QToolBar* bar,QAction* preview,Viewport* viewport) {
    auto reset=bar->addAction(silk("control_start"),"Return to texture tick zero");
    auto play=bar->addAction(silk("control_play"),"Play texture animations");
    play->setCheckable(true);
    auto tick=new QSpinBox;
    tick->setPrefix("Tick ");
    tick->setRange(0,1000000000);
    tick->setToolTip("Preview material frames and UV scrolling at 30 ticks per second");
    tick->setKeyboardTracking(false);
    auto field=bar->addWidget(tick);
    auto timer=new TextureClock(bar);
    timer->setTimerType(Qt::PreciseTimer);
    QObject::connect(play,&QAction::toggled,timer,[=](bool active){
        play->setIcon(silk(active?"control_pause":"control_play"));
        play->setText(active?"Pause texture animations":"Play texture animations");
        if (!active) {timer->stop();return;}
        timer->origin=tick->value();
        timer->elapsed.start();
        timer->start(1000/30);
    });
    QObject::connect(timer,&QTimer::timeout,viewport,[=]{
        auto next=timer->origin+timer->elapsed.elapsed()*30/1000;
        if (next>=tick->maximum()) {play->setChecked(false);next=tick->maximum();}
        QSignalBlocker block(tick);
        tick->setValue(int(next));
        viewport->seekTextures(tick->value());
    });
    QObject::connect(tick,&QSpinBox::valueChanged,viewport,[=](int value){
        play->setChecked(false);
        viewport->seekTextures(value);
    });
    QObject::connect(tick->findChild<QLineEdit*>(),&QLineEdit::textEdited,play,[play]{
        play->setChecked(false);
    });
    QObject::connect(reset,&QAction::triggered,bar,[=]{
        play->setChecked(false);
        tick->setValue(0);
    });
    auto show=[=](bool active){
        if (!active) {
            play->setChecked(false);
            tick->setValue(0);
        }
        for (auto action:{reset,play,field}) action->setVisible(active);
    };
    QObject::connect(preview,&QAction::toggled,bar,show);
    show(preview->isChecked());
}
