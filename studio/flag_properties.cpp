#include "studio.h"
#include "inspector.h"

namespace {
// Bit locations from GRID.H. Preserve unknown bits during a checkbox edit.
constexpr const char* surface[]={"Usable","Safe","Deadly","Water","Slippy","Bouncy","Checkpoint",
    "FreeformSlippy","Soft","ExtendHopHeight","SimpleSlippy","Cliff","PopDeath",nullptr,
    "BounceWallNorth","BounceWallEast","EntityNorth","EntityEast","EntitySouth","EntityWest"};
}

unsigned Studio::flagMask(const std::string& type,const QString& key) {
    // ZONE.H. Leave unused and outro bits in the original mask.
    if (type=="CameraZone") {
        if (key=="AllowTurnAfterEntry") return 4;
        if (key=="AbsoluteY") return 8;
        if (key=="SkipCheckpointZoom") return 16;
        return 0;
    }
    if (type!="GridSquare" && type!="FormSquare") return 0;
    for (size_t bit=0;bit<std::size(surface);++bit)
        if (surface[bit] && key==surface[bit]) return 1u<<bit;
    return 0;
}

void Studio::inspectFlags() {
    unsigned common=~0u,any=0;
    for (int index:selection) {
        const auto& fields=doc.objects[index].properties;
        auto flags=fields.find("Flags");
        if (flags==fields.end()) return;
        bool valid=false;
        unsigned value=QString::fromStdString(flags->second).toUInt(&valid);
        if (!valid) return;
        common&=value;
        any|=value;
    }
    const auto& type=doc.objects[selected].type;
    auto add=[&](const QString& group,const QString& key,unsigned mask){
        if ((common^any)&mask) properties->mixed(group,key,"true");
        else properties->field(group,key,(common&mask)?"true":"false",true);
    };
    if (type=="CameraZone") {
        for (auto key:{"AllowTurnAfterEntry","AbsoluteY","SkipCheckpointZoom"})
            add("Camera flags",key,flagMask(type,key));
        return;
    }
    for (auto key:surface) if (key) {
        auto mask=flagMask(type,key);
        // Only show switches consumed by PlatformMotion and FrogMovement.
        // The raw Flags field keeps the rest of the 16-bit form data.
        constexpr unsigned platformFlags=1|2|4|8|256|4096|16384;
        if (type=="FormSquare" && !(mask&platformFlags)) continue;
        add("Surface flags",key,mask);
    }
}
