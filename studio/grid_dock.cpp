#include "studio.h"
#include "grid_editor.h"
#include "viewport.h"
#include "icons.h"
#include "inspector.h"
#include <QDockWidget>
#include <QTabWidget>
#include <QToolBar>
#include <QStatusBar>

void Studio::bindGrid() {
    auto grid=static_cast<GridEditor*>(gridDock->widget());
    grid->insert=[this](const auto& layers){addGridLayers(layers);};
    auto toggle=gridDock->toggleViewAction();
    toggle->setIcon(silk("table_edit"));
    toggle->setShortcut(QKeySequence(Qt::Key_F3));
    connect(tabs,&QTabWidget::currentChanged,this,[this,toggle] {
        toggle->setShortcut(activeScript()?QKeySequence():QKeySequence(Qt::Key_F3));
    });
    toggle->setToolTip("Edit collision grid (F3)");
    auto bar=findChild<QToolBar*>("Level Geometry");
    bar->addAction(toggle);
    connect(wireAction,&QAction::toggled,gridDock,[this](bool active){
        if (active) gridDock->hide();
    });
    connect(stopAction,&QAction::enabledChanged,gridDock,[this](bool playing){
        if (playing) gridDock->hide();
    });
    connect(toggle,&QAction::toggled,viewport,[this,grid](bool active){
        if (active) {
            if (stopAction->isEnabled()) endPlay();
            properties->commitEdit();
            leaveCamera();
            tabs->setCurrentWidget(viewport);
            wireAction->setChecked(false);
            viewport->clearSelection();
            viewport->endLocalPoints();
        }
        grid->activate(active);
        if (active) {
            grid->sync(selection);
            statusBar()->showMessage("Draw Tiles adds collision in empty cells. Choose a surface to paint existing tiles. Esc returns to Select.",10000);
        }
    });
}
