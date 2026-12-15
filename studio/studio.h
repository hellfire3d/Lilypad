#pragma once
#include "scene.h"
#include <QMainWindow>
#include <QUndoStack>
#include <QSet>
#include <optional>
#include <functional>

class Viewport;
class TreeWidget;
class Inspector;
class QTabWidget;
class QPlainTextEdit;

class Studio final : public QMainWindow {
    QTabWidget* tabs;
    Viewport* viewport;
    QToolBar* cameraBar=nullptr;
    TreeWidget* explorer;
    Inspector* properties;
    class MaterialBrowser* browser;
    QDockWidget* materialDock;
    QDockWidget* gridDock=nullptr;
    void bindGrid();
    QMenu* viewMenu;
    QAction *playAction, *pauseAction, *stopAction, *wireAction;
    QByteArray editorLayout;
    Qt::WindowStates editorWindowState;
    void bindPlayFullscreen();
    void setPlayFullscreen(bool);
    Document doc;
    bool scriptChanged=false;
    std::optional<Object> cameraBefore;
    void historyActions(QMenu*,class QToolBar*);
    void rememberProperties(std::vector<int>,std::vector<Object>);
    void rememberInsertion(size_t);
    void rememberTree(std::function<void()>);
    QAction *duplicateAction,*clearAction;
    QAction *moveAction;
    void localPointMenu(QMenu&);
    void treeActions();
    void browseObjects();
    void updateTreeActions();
    void editTree(bool duplicate);
    void exchangeTree(struct TreeEdit&);
    bool moveTree(int target,bool preview);
    void finishCameraEdit();
    QString file;
    int selected=-1;
    std::vector<int> selection;
    void selectionChanged();
    void inspectProperties();
    void selectCollision();
    void insertCollision();
    void addGridLayers(const std::vector<struct GridLayer>&);
    void inspectFlags();
    static unsigned flagMask(const std::string&,const QString&);
    int editingCamera=-1;
    Camera savedView;
    QAction *cameraAction, *leaveCameraAction;
    void insertZone(int workspace,int next);
    QAction *addCameraAction,*addRegionAction;
    const Object* selectedCameraParent() const;
    bool prepareCameraChild(Object&);
    void insertPath(const std::string&,int workspace,int next);
    void toggleCamera();
    void leaveCamera();
    void syncCamera();
    void cameraChanged(bool finished);
    void validateCamera(const Object&) const;
    void createMenus();
    QAction* lineNumbers=nullptr;
    void scriptActions(QMenu*);
    void createExplorer();
    void bindReferences();
    void pickReference(QString key,QSet<int> targets);
    void cancelReference();
    void chooseReference(int index);
    void revealReference(int id,bool focus);
    QString pendingReference;
    QSet<int> availableTargets;
    bool eventFilter(QObject*,QEvent*) override;
    void entityTools();
    void geometryTools(class QToolBar*,QMenu*);
    void inspectGeometry();
    bool editGeometry(QString name,QString text);
    void commitGeometry();
    void assignMaterial();
    void paintMaterial(QString path,int mode,double radius);
    void extrude();
    void rebuildTree(int focusIndex=0);
    void inspect(int index);
    bool editProperty(QString name,QString text);
    void insertObject(const std::string& type);
    bool prepareContact(Object&);
    bool modelChoices(const Object&,const std::string& key,QString category,bool mixed);
    void inspectAnimation(const Object&);
    void changeModel(Object&,const std::string&);
    void inspectVisuals(const Object&);
    static bool visualField(const std::string&,const std::string&);
    static bool animationField(const std::string&);
    void editScript(int index);
    void showScriptLine(int index,int line);
    void reportFailure(const std::exception&);
    bool checkScripts(bool beforePlay);
    void closeTab();
    bool confirmClose();
    bool save(bool saveAs);
    void install();
    void openLevel();
    QStringList linkedLevels() const;
    void updateTitle();
    void endPlay();
    void load(const QString&);
    QPlainTextEdit* activeScript() const;
protected:
    void closeEvent(QCloseEvent*) override;
public:
    explicit Studio(const QString& path);
    void play(bool demo=false);
    QString lastError;
private:
    // Its destructor emits cleanChanged. Keep the document and title alive until then.
    QUndoStack history;
};
