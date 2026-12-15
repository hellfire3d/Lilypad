#include "icons.h"
#include <QPixmap>
#include <map>

QIcon silk(const char* name) {
    return QIcon(QStringLiteral(":/silk/%1.png").arg(name));
}

QIcon objectIcon(const std::string& type) {
    // OpenRBX RobloxTreeCtrl.cpp::loadImages and ReflectionMetadata.xml.
    static const QPixmap strip(":/res/png_133.png");
    static const std::map<std::string,int> original{
        {"Workspace",19},{"Camera",5},{"Script",6},{"Lighting",13},
        {"IntValue",4},{"NumberValue",4},{"StringValue",4},{"FileNameValue",4},
        {"BoolValue",4},{"Vector3Value",4},{"ObjectValue",4},
        {"LevelGeometry",2},{"SpriteBillboard",7}
    };
    static const std::map<std::string,const char*> extra{
        {"UVAnimation","arrow_refresh"},
        {"ShadowFrame","picture"},
        {"Sound","sound"},
        {"SoundGroup","folder"},
        {"ModelParts","folder"},{"MeshPart","brick"},
        {"CameraZone","camera_link"},{"CameraRegion","shape_square_link"},
        {"GridStack","layers"},{"GridSquare","shape_square"},{"FormSquare","shape_square"},
        {"CollisionBox","shape_handles"},{"CollisionPoint","vector"},
        {"CollisionSphere","shape_handles"},{"CollisionCylinder","shape_handles"},
        {"MeshEntity","brick"},{"Folder","folder"},{"Darkness","contrast_high"},
        {"SpawnLocation","flag_green"},{"StarterGui","application_form"},
        {"ScreenGui","application"},{"Frame","layout"},{"ImageLabel","picture"},
        {"ImageButton","picture_go"},{"TextLabel","font"},{"TextButton","textfield"},
        {"Player","user"},{"Players","group"},{"Path","map"},{"LineSegment","arrow_right"},
        {"ArcSegment","arrow_rotate_clockwise"},{"SplineSegment","arrow_branch"}
    };
    static std::map<std::string,QIcon> cache;
    if (auto it=extra.find(type);it!=extra.end()) {
        if (!cache.contains(type)) cache.emplace(type,silk(it->second));
        return cache.at(type);
    }
    const auto i=original.find(type);
    const int index=i==original.end()?0:i->second;
    if (!cache.contains(type)) cache.emplace(type,QIcon(strip.copy(index*16,0,16,16)));
    return cache.at(type);
}
