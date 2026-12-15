#pragma once
#include "StudioGrid.h"
#include <QSet>
#include <functional>

struct Document;

// Bind the original Studio property controls to the current scene selection.
class Inspector final : public PropertiesPane {
    PropertyGridUpdateContext context;
    QSet<QString> collapsed;
    QString currentType,currentName;
    bool cameraReference(const QString& key) const;
    bool resetting=false;
    PropertyGridItem* section(const QString& group);
public:
    std::function<bool(QString,QString)> change;
    std::function<void()> browseModel, browseFile;
    void fileField(QString key, QString value);
    void modelField(QString value) { fileField("Model",value); }
    std::function<void(QString,int,QSet<int>,QPoint)> referenceMenu;
    std::function<void()> resetReferences;
    void begin(QString type,QString name);
    void field(QString group,QString key,QString value,bool editable=false);
    void mixed(QString group,QString key,QString example);
    void reference(QString group,QString key,QString value,const Document& doc);
    QSet<int> referenceTargets(const QString& key,int current,const Document& doc) const;
    void numericChoice(QString group,QString key,int index,const QStringList& choices,int first=0);
    void choice(QString group,QString key,int index,const QStringList& labels);
    void level(QString key,QString value,const QStringList& files);
    void finish();
    void commitEdit();
    void coordinate(QString key,QString value);
};
