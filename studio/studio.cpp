#include "studio.h"
#include "content_paths.h"
#include "settings.h"
#include "icons.h"
#include "value_objects.h"
#include "material_browser.h"
#include "viewport.h"
#include "inspector.h"
#include "WhidbeyStyle.h"
#include "WorkspaceTabButtons.h"
#include "TreeWidget.h"
#include "ImageManager.h"
#include "Resources.h"
#include "CommandIds.h"
#include <QApplication>
#include <QFileDialog>
#include <QCloseEvent>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QSettings>
#include <QStatusBar>
#include <QTabBar>
#include <QToolBar>
#include <algorithm>

static QString bin() { return QCoreApplication::applicationDirPath(); }

static auto demoScript(Document& doc) {
    auto flag=std::find_if(doc.objects.begin(),doc.objects.end(),[](const Object& o){
        return o.type=="BoolValue" && o.name=="RunAsDemo" && o.properties.at("Value")=="true";
    });
    if (flag==doc.objects.end()) return flag;
    return std::find_if(doc.objects.begin(),doc.objects.end(),[&](const Object& o){
        return o.type=="Script" && o.id==flag->parent;
    });
}

Studio::Studio(const QString& path) {
    // OpenRBX MainFrm.cpp uses a document-mode workspace with its own close/scroll controls.
    tabs=new QTabWidget(this);
    tabs->setDocumentMode(true);
    tabs->setMovable(true);
    tabs->tabBar()->setFont(WhidbeyStyle::iconTitleFont());
    auto buttons=new WorkspaceTabButtons(tabs);
    buttons->onClose([this]{closeTab();});
    tabs->setCornerWidget(buttons,Qt::TopRightCorner);
    setCentralWidget(tabs);
    viewport=new Viewport(tabs);
    viewport->error=[this](const std::exception& error) {
        reportFailure(error);
        if (stopAction->isEnabled()) endPlay();
    };
    createMenus();
    createExplorer();
    if (!QApplication::arguments().contains("--snapshot"))
        restoreState(QSettings().value("layout").toByteArray());
    load(path);
    if (doc.objects.empty() && !path.isEmpty()) load({});
}

void Studio::createMenus() {
    auto& images=ImageManager::instance();
    images.loadCommandImages();
    images.loadToolBar(135);
    images.loadToolBar(137);
    auto fileMenu=menuBar()->addMenu("&File");
    auto edit=menuBar()->addMenu("&Edit");
    viewMenu=menuBar()->addMenu("&View");
    auto insert=menuBar()->addMenu("&Insert");
    auto tools=menuBar()->addMenu("&Tools");
    auto toolbar=[this](QString name,QSize size){
        auto* widget=addToolBar(name);
        widget->setObjectName(name);
        widget->setIconSize(size);
        widget->setProperty("baseIconSize",size);
        viewMenu->addAction(widget->toggleViewAction());
        return widget;
    };
    auto bar=toolbar("Standard",{15,16});
    auto action=[&](QMenu* menu,unsigned image,QString label,QKeySequence key,auto run) {
        auto a=menu->addAction(images.icon(image),label,key,this,run);
        bar->addAction(a);
        return a;
    };
    action(fileMenu,ID_FILE_NEW,"&New",QKeySequence::New,[this]{if(confirmClose())load({});});
    action(fileMenu,ID_FILE_OPEN,"&Open...",QKeySequence::Open,[this]{
        auto path=QFileDialog::getOpenFileName(this,"Open",QFileInfo(file).absolutePath(),"Lilypad levels (*.ffs)");
        if (!path.isEmpty() && confirmClose()) load(path);
    });
    fileMenu->addAction(silk("map"),"Open &Frogger Level...",this,&Studio::openLevel);
    fileMenu->addAction("&Close",QKeySequence::Close,this,&Studio::closeTab);
    fileMenu->addSeparator();
    action(fileMenu,ID_FILE_SAVE,"&Save",QKeySequence::Save,[this]{save(false);});
    fileMenu->addAction("Save &As...",QKeySequence::SaveAs,this,[this]{save(true);});
    fileMenu->addSeparator();
    fileMenu->addAction(silk("package_add"),"&Install Frogger Content...",this,&Studio::install);
    fileMenu->addSeparator();
    fileMenu->addAction("E&xit",this,&QWidget::close);
    bar->addSeparator();
    for (auto [image,label,key,fn]:{
        std::tuple(ID_EDIT_CUT,"Cu&t",QKeySequence::Cut,&QPlainTextEdit::cut),
        std::tuple(ID_EDIT_COPY,"&Copy",QKeySequence::Copy,&QPlainTextEdit::copy),
        std::tuple(ID_EDIT_PASTE,"&Paste",QKeySequence::Paste,&QPlainTextEdit::paste)}) {
        auto a=action(edit,image,label,key,[this,fn]{if(auto editor=activeScript()) (editor->*fn)();});
        a->setShortcutContext(Qt::WidgetShortcut);
        a->setEnabled(false);
        connect(tabs,&QTabWidget::currentChanged,this,[this,a]{a->setEnabled(activeScript()!=nullptr);});
    }
    edit->addSeparator();
    clearAction=edit->addAction(images.icon(ID_EDIT_CLEAR),"Clear",QKeySequence::Delete,this,[this]{editTree(false);});
    duplicateAction=edit->addAction(silk("page_copy"),"&Duplicate",QKeySequence("Ctrl+D"),this,[this]{editTree(true);});
    historyActions(edit,bar);
    edit->addSeparator();
    scriptActions(edit);
    insert->addAction(objectIcon("Folder"),"&Folder",this,[this]{insertObject("Folder");});
    insert->addAction(objectIcon("Script"),"&Script",this,[this]{insertObject("Script");});
    values::menu(*insert,[this](const char* type){insertObject(type);});
    insert->addAction(objectIcon("CameraZone"),"&CameraZone",this,[this]{insertObject("CameraZone");});
    addCameraAction=insert->addAction(objectIcon("Camera"),"Add Camera",this,[this]{insertObject("Camera");});
    addRegionAction=insert->addAction(objectIcon("CameraRegion"),"Add CameraRegion",this,[this]{insertObject("CameraRegion");});
    addCameraAction->setEnabled(false);
    addRegionAction->setEnabled(false);
    insert->addAction(objectIcon("UVAnimation"),"UV Animation",this,[this]{insertObject("UVAnimation");});
    insert->addAction(silk("layers"),"Water Motion",this,[this]{insertObject("WaterMotion");});
    insert->addAction(objectIcon("MeshEntity"),"MeshEntity...",this,[this]{insertObject("MeshEntity");});
    auto paths=insert->addMenu(objectIcon("Path"),"&Path");
    paths->addAction(objectIcon("Path"),"New Path",this,[this]{insertObject("Path");});
    paths->addSeparator();
    for (auto type:{"LineSegment","ArcSegment","SplineSegment"})
        paths->addAction(objectIcon(type),type,this,[this,type]{insertObject(type);});
    insert->addAction(objectIcon("Sound"),"Sound...",this,[this]{insertObject("Sound");});
    insert->addAction(objectIcon("Sound"),"Spatial Sound...",this,[this]{insertObject("SpatialSound");});
    insert->addAction(objectIcon("SoundGroup"),"SoundGroup",this,[this]{insertObject("SoundGroup");});
    for (auto type:{"CollisionBox","CollisionSphere","CollisionCylinder","CollisionPoint","FormSquare"})
        insert->addAction(objectIcon(type),type,this,[this,type]{insertObject(type);});
    auto gui=insert->addMenu(objectIcon("ScreenGui"),"GUI");
    for (auto type:{"ScreenGui","Frame","TextLabel","ImageLabel","TextButton","ImageButton"})
        gui->addAction(objectIcon(type),type,this,[this,type]{insertObject(type);});
    insert->addAction(objectIcon("SpriteBillboard"),"Sprite&Billboard...",this,[this]{insertObject("SpriteBillboard");});
    insert->addAction(silk("paintcan"),"&Material...",this,&Studio::assignMaterial);
    insert->addAction(silk("shape_square_link"),"Grid Square",this,&Studio::insertCollision);
    wireAction=tools->addAction(silk("table"),"&Wireframe",QKeySequence(Qt::Key_F4));
    wireAction->setCheckable(true);
    tools->addAction(silk("script_code"),tr("Check Script Syntax"),QKeySequence("Ctrl+Shift+K"),
                     this,[this]{checkScripts(false);});
    bar=toolbar("Run",{16,16});
    playAction=action(tools,ID_RUN_RUN,"&Run",QKeySequence(Qt::Key_F5),[this]{play();});
    auto demo=tools->addAction(silk("picture_go"),tr("Run &Demo"),this,[this]{play(true);});
    connect(tools,&QMenu::aboutToShow,this,[this,demo]{
        demo->setEnabled(!stopAction->isEnabled() && demoScript(doc)!=doc.objects.end());
    });
    pauseAction=action(tools,ID_RUN_PAUSE,"&Pause",QKeySequence(Qt::Key_F6),[this]{
        viewport->pause(true);
        playAction->setEnabled(true);
        pauseAction->setEnabled(false);
        statusBar()->showMessage("Paused    F5 to resume");
    });
    stopAction=action(tools,ID_RUN_RESET,"&Reset",QKeySequence(Qt::SHIFT|Qt::Key_F5),[this]{endPlay();});
    tools->addSeparator();
    tools->addAction(silk("cog"),"&Settings...",this,[this]{showSettings(this,viewport);});
    pauseAction->setEnabled(false);
    stopAction->setEnabled(false);
    bindPlayFullscreen();
    geometryTools(toolbar("Level Geometry",{16,16}),tools);
    // OpenRBX MainFrm.cpp places resource 145 on its own top row.
    const auto* cameraTools=Resources::toolBar(145);
    images.loadToolBar(cameraTools->id);
    addToolBarBreak(Qt::TopToolBarArea);
    cameraBar=toolbar("Camera",{cameraTools->width,cameraTools->height});
    for (auto id:cameraTools->buttons) {
        auto label=Resources::string(id).section('\n',-1);
        auto button=cameraBar->addAction(images.icon(id),label,this,[this,id] {
            tabs->setCurrentWidget(viewport);
            viewport->cameraCommand(id);
        });
        button->setProperty("commandId",id);
    }
    viewMenu->addAction(objectIcon("IntValue"),tr("&Object Browser"),this,&Studio::browseObjects);
    viewMenu->addSeparator();
    cameraAction=viewMenu->addAction(silk("camera_edit"),"Edit &Camera",this,&Studio::toggleCamera);
    cameraAction->setEnabled(false);
    leaveCameraAction=viewMenu->addAction(silk("camera_go"),"Return to Editor Camera",QKeySequence(Qt::Key_Escape),this,&Studio::leaveCamera);
    leaveCameraAction->setEnabled(false);
}
void Studio::updateTitle() {
    QString name=file.isEmpty()?"Place1":QFileInfo(file).fileName();
    setWindowTitle(name+"[*] - Lilypad Studio");
    tabs->setTabText(tabs->indexOf(viewport),name+(isWindowModified()?"*":""));
}
void Studio::load(const QString& path) {
    auto input=path.isEmpty()?bin()+"/first.ffs":QFileInfo(path).absoluteFilePath();
    try {
        auto data=Document::read(input.toStdWString());
        leaveCamera();
        viewport->load(data,contentRoot(input.toStdWString()));
        endPlay();
        while (tabs->count()) {
            auto old=tabs->widget(0);
            tabs->removeTab(0);
            if (old!=viewport) delete old;
        }
        tabs->addTab(viewport,QString());
        history.clear();
        scriptChanged=false;
        wireAction->setChecked(false);
        doc=std::move(data);
        file=path.isEmpty()?QString():input;
        browser->setLevel(file);
        setWindowModified(false);
        updateTitle();
        rebuildTree();
        statusBar()->showMessage(tr("%1 faces").arg(viewport->faceCount()));
    } catch (const std::exception& ex) {
        lastError=QString::fromUtf8(ex.what());
        if (!QApplication::arguments().contains("--snapshot")) QMessageBox::warning(this,"Open",lastError);
    }
}

bool Studio::save(bool saveAs) {
    properties->commitEdit();
    finishCameraEdit();
    QString path=file;
    if (path.isEmpty() || saveAs)
        path=QFileDialog::getSaveFileName(this,"Save As",file,"Lilypad levels (*.ffs)");
    if (path.isEmpty()) return false;
    if (!file.isEmpty() && projectDirectory(path)!=projectDirectory(file) &&
        QFileInfo(projectDirectory(file)+"/vram").isDir()) {
        if (QMessageBox::question(this,"Save As","Save outside this project without copying its assets?")!=QMessageBox::Yes)
            return false;
    }
    try {
        auto text=doc.serialize();
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly) || out.write(text.data(),text.size())!=qint64(text.size()) || !out.commit())
            throw std::runtime_error(out.errorString().toStdString());
        if (QFileInfo(file).absolutePath()!=QFileInfo(path).absolutePath() || file.isEmpty()) {
            leaveCamera();
            endPlay();
            viewport->load(doc,contentRoot(QFileInfo(path).absoluteFilePath().toStdWString()));
        }
        file=path;
        browser->setLevel(file);
        scriptChanged=false;
        history.setClean();
        setWindowModified(false);
        updateTitle();
        return true;
    } catch (const std::exception& ex) {
        QMessageBox::warning(this,"Save",QString::fromUtf8(ex.what()));
        return false;
    }
}
bool Studio::confirmClose() {
    properties->commitEdit();
    if (!isWindowModified()) return true;
    auto choice=QMessageBox::question(this,"Lilypad Studio","Save changes to this level?",
            QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel);
    return choice==QMessageBox::Discard || (choice==QMessageBox::Save && save(false));
}
void Studio::closeTab() {
    if (tabs->currentWidget()==viewport) {
        if (confirmClose()) load({});
    } else {
        delete tabs->currentWidget();
    }
}
void Studio::closeEvent(QCloseEvent* e) {
    if (confirmClose()) {
        QSettings().setValue("layout",editorLayout.isEmpty()?saveState():editorLayout);
        e->accept();
    } else e->ignore();
}
void Studio::play(bool demo) {
    properties->commitEdit();
    if (!stopAction->isEnabled() && !checkScripts(true)) return;
    leaveCamera();
    tabs->setCurrentWidget(viewport);
    try {
        lastError.clear();
        if (stopAction->isEnabled()) viewport->pause(false);
        else if (demo) {
            Document preview=doc;
            auto script=demoScript(preview);
            if (script==preview.objects.end()) throw std::runtime_error("This scene has no demo script.");
            script->properties["Enabled"]="true";
            viewport->play(preview);
        } else viewport->play(doc);
        playAction->setEnabled(false);
        pauseAction->setEnabled(true);
        stopAction->setEnabled(true);
        cameraBar->setEnabled(false);
        statusBar()->showMessage((demo ? tr("Running demo") : tr("Running")) +
            tr("    F11 for fullscreen    F6 to pause    Shift+F5 to reset"));
    } catch (const std::exception& ex) {
        reportFailure(ex);
    }
}
void Studio::endPlay() {
    viewport->stop();
    cameraBar->setEnabled(editingCamera<0);
    playAction->setEnabled(true);
    pauseAction->setEnabled(false);
    stopAction->setEnabled(false);
    if (lastError.isEmpty()) statusBar()->showMessage("Ready");
}
