#pragma once
#include "icons.h"
#include <QMenu>

namespace values {
struct Type { const char* name; const char* initial; };
inline constexpr Type types[]={
    {"BoolValue","false"},{"IntValue","0"},{"NumberValue","0"},
    {"ObjectValue","@0"},{"StringValue","\"\""},{"FileNameValue","\"\""},{"Vector3Value","0 0 0"}
};
inline const char* initial(const std::string& type) {
    for (auto entry:types) if (entry.name==type) return entry.initial;
    return nullptr;
}
template<class Insert>
void menu(QMenu& parent,Insert insert) {
    auto sub=parent.addMenu(objectIcon("IntValue"),QObject::tr("Value"));
    for (auto entry:types)
        sub->addAction(objectIcon(entry.name),entry.name,sub,[insert,entry]{insert(entry.name);});
}
}
