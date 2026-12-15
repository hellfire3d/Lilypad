#pragma once
#include "document.h"

// Zones index shots by heading. Spawn shots are selected by reference.
inline const Object* cameraParent(const Document& doc,const Object& item) {
    if (item.type=="CameraZone" || item.type=="SpawnLocation") return &item;
    if (item.type=="Camera" || item.type=="CameraRegion")
        for (const auto& parent:doc.objects)
            if (parent.id==item.parent && (parent.type=="CameraZone" || parent.type=="SpawnLocation"))
                return &parent;
    return nullptr;
}

inline bool zoneShot(const Document& doc,const Object& item) {
    const auto* parent=cameraParent(doc,item);
    return parent && parent->type=="CameraZone";
}
