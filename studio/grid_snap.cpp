#include "grid_snap.h"
#include "icons.h"
#include "viewport.h"
#include <QActionGroup>
#include <QMenu>
#include <QSettings>
#include <QToolBar>
#include <QToolButton>

void addGridSnap(QToolBar* bar,QMenu* tools,Viewport* view) {
    auto menu=tools->addMenu(silk("table_gear"),"Grid Snap");
    auto enabled=menu->addAction("Enable Grid Snap");
    enabled->setCheckable(true);
    enabled->setChecked(QSettings().value("GridSnap/Enabled",false).toBool());
    menu->addSeparator();
    auto group=new QActionGroup(menu);
    constexpr int tile=int(handles::stud);
    int saved=QSettings().value("GridSnap/Step",tile).toInt();
    for (int step=tile;step>=2;step/=2) {
        auto text=step==tile?QString("%1 units (1 tile)").arg(tile)
                            :QString("%1 units (1/%2 tile)").arg(step).arg(tile/step);
        auto choice=menu->addAction(text);
        choice->setData(step);
        choice->setCheckable(true);
        group->addAction(choice);
        if (saved==step) choice->setChecked(true);
    }
    if (!group->checkedAction()) group->actions().first()->setChecked(true);
    menu->addSeparator();
    auto world=menu->addAction("Align geometry to world grid");
    world->setCheckable(true);
    world->setChecked(QSettings().value("GridSnap/World",true).toBool());

    auto toggle=bar->addAction(menu->icon(),"Snap");
    toggle->setCheckable(true);
    auto button=qobject_cast<QToolButton*>(bar->widgetForAction(toggle));
    button->setMenu(menu);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto update=[=] {
        int step=group->checkedAction()->data().toInt();
        view->gridSnap=enabled->isChecked()?handles::Snap{step,world->isChecked()}:handles::Snap{};
        toggle->setChecked(enabled->isChecked());
        toggle->setText(QString("Snap %1").arg(step));
        toggle->setToolTip(QString("Grid Snap (%1 units). Hold Alt to bypass while dragging.").arg(step));
    };
    QObject::connect(toggle,&QAction::triggered,enabled,&QAction::setChecked);
    QObject::connect(enabled,&QAction::toggled,view,[=](bool on){
        QSettings().setValue("GridSnap/Enabled",on);
        update();
    });
    QObject::connect(world,&QAction::toggled,view,[=](bool on){
        QSettings().setValue("GridSnap/World",on);
        update();
    });
    QObject::connect(group,&QActionGroup::triggered,view,[=](QAction* choice){
        QSettings().setValue("GridSnap/Step",choice->data());
        enabled->setChecked(true);
        update();
    });
    update();
}
