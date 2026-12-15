#pragma once
#include "scene.h"
#include <QMap>
#include <QString>

namespace api {
enum Kind { Class=3, Function=4, Property=6, Event=8 };
struct Member {
    Kind kind;
    QString declaration,description;
    int source=-1;
    int line=0;
    QString group;
    int target=0;
};
using Members=QMap<QString,Member>;
using Classes=QMap<QString,Members>;
void describePath(Members&,const QString& type,const Object* instance=nullptr);
Classes catalog(const Document&,const Scene*,int selected);
}
