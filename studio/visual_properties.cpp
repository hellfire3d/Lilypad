#include "studio.h"
#include "inspector.h"
#include <algorithm>

namespace {
struct Setting {const char* group;const char* key;const char* fallback;};
constexpr Setting clockFields[]={
    {"Animation","ImageTick","0"},{"Animation","ImageStep","1"}
};
constexpr Setting billboard[]={
    {"Transform","WorldSize","false"},
    {"Appearance","ImageTint","128 128 128"},{"Appearance","BlendMode","\"Opaque\""},
    {"Glow","Glow","\"\""},{"Glow","Tint","128 128 128"},
    {"Glow","GlowBlendMode","\"Add\""},{"Glow","GlowScale","1"}
};
constexpr Setting gui[]={
    {"Transform","AnchorPoint","0 0"},
    {"Appearance","Visible","true"},{"Appearance","Color","255 255 255"},
    {"Appearance","Opacity","1"},{"Appearance","BlendMode","\"Normal\""}
};
constexpr Setting alignment{"Appearance","TextXAlignment","\"Left\""};
constexpr Setting fullscreen{"Transform","FillViewport","false"};
constexpr Setting referenceSize{"Transform","ReferenceSize","0 0"};

template<class F> void settings(const std::string& type,F visit) {
    const bool sprite=type=="SpriteBillboard";
    const bool image=type=="ImageLabel" || type=="ImageButton";
    const bool text=type=="TextLabel" || type=="TextButton";
    if (sprite || image) for (auto& field:clockFields) visit(field);
    if (sprite) for (auto& field:billboard) visit(field);
    if (image || text || type=="Frame") for (auto& field:gui) visit(field);
    if (text) visit(alignment);
    if (type=="Frame") visit(fullscreen);
    if (type=="ScreenGui") visit(referenceSize);
}

std::string read(const Object& obj,const Setting& setting) {
    const auto& fields=obj.properties;
    const std::string_view key=setting.key;
    if (!fields.contains("ImageStep") && fields.contains("ImageTick")) {
        bool automatic=fields.at("ImageTick").starts_with('-');
        if (key=="ImageStep") return automatic?"1":"0";
        if (key=="ImageTick" && automatic) return "0";
    }
    if (key=="TextXAlignment" && !fields.contains(setting.key) &&
        fields.contains("Right") && fields.at("Right")=="true") return "\"Right\"";
    return fields.contains(setting.key)?fields.at(setting.key):setting.fallback;
}
}

bool Studio::visualField(const std::string& type,const std::string& key) {
    bool found=false;
    settings(type,[&](const Setting& field){if (key==field.key) found=true;});
    return found;
}

void Studio::inspectVisuals(const Object& obj) {
    const QStringList modes={obj.type=="SpriteBillboard"?"Opaque":"Normal","Average","Add","Subtract","QuarterAdd"};
    settings(obj.type,[&](const Setting& setting) {
        auto key=QString::fromLatin1(setting.key);
        auto value=read(obj,setting);
        bool mixed=std::any_of(selection.begin(),selection.end(),[&](int i){
            return read(doc.objects[i],setting)!=value;
        });
        auto text=QString::fromStdString(value);
        if (key.endsWith("BlendMode") || key=="TextXAlignment") {
            auto choices=key=="TextXAlignment"?QStringList{"Left","Center","Right"}:modes;
            properties->choice(setting.group,key,mixed?-1:choices.indexOf(text.remove('"')),choices);
        } else if (mixed) properties->mixed(setting.group,key,text);
        else properties->field(setting.group,key,text,true);
    });
}
