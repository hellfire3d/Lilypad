#include "studio.h"
#include "viewport.h"
#include <QDockWidget>
#include <QMenuBar>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>

void Studio::bindPlayFullscreen() {
    auto fullscreen=viewMenu->addAction(tr("Fullscreen Game"),QKeySequence(Qt::Key_F11));
    fullscreen->setCheckable(true);
    fullscreen->setAutoRepeat(false);
    fullscreen->setEnabled(false);
    // Keep the shortcuts active when their menus and toolbars are hidden.
    addActions({fullscreen,playAction,pauseAction,stopAction});
    connect(fullscreen,&QAction::toggled,this,&Studio::setPlayFullscreen);
    connect(stopAction,&QAction::enabledChanged,fullscreen,[fullscreen](bool playing) {
        if (!playing) fullscreen->setChecked(false);
        fullscreen->setEnabled(playing);
    });
    connect(tabs,&QTabWidget::currentChanged,fullscreen,[this,fullscreen] {
        if (tabs->currentWidget()!=viewport) fullscreen->setChecked(false);
    });
}

void Studio::setPlayFullscreen(bool enabled) {
    // Keep the OpenGL viewport in its original window so play continues uninterrupted.
    if (enabled) {
        tabs->setCurrentWidget(viewport);
        editorWindowState=windowState();
        editorLayout=saveState();
        for (auto bar:findChildren<QToolBar*>(Qt::FindDirectChildrenOnly)) bar->hide();
        for (auto dock:findChildren<QDockWidget*>(Qt::FindDirectChildrenOnly)) dock->hide();
    }
    menuBar()->setVisible(!enabled);
    statusBar()->setVisible(!enabled);
    tabs->cornerWidget(Qt::TopRightCorner)->setVisible(!enabled);
    tabs->tabBar()->setVisible(!enabled);
    if (enabled) {
        setWindowState(Qt::WindowFullScreen);
    } else {
        setWindowState(editorWindowState);
        restoreState(editorLayout);
        editorLayout.clear();
        // Windows can report a normal window after fullscreen exit. A zero-delay
        // callback runs before that native notification, so use a timer here.
        if (editorWindowState.testFlag(Qt::WindowMaximized))
            QTimer::singleShot(1,this,[this] {
                if (windowState()==Qt::WindowNoState) showMaximized();
            });
    }
    if (tabs->currentWidget()==viewport) viewport->setFocus();
}
