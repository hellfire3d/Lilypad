#include "inspector.h"
#include "gui_dimension_field.h"
#include "decimal.h"
#include "document.h"
#include <QRegularExpression>
#include <QSet>

namespace {
template<class Base>
class Field : public Base {
public:
    using Base::Base;
    std::function<bool(QString)> apply;
    void onValueChanged(QString value) override {
        if (!this->isReadOnly() && apply && apply(value)) Base::onValueChanged(value);
        else this->setValue(this->value());
    }
};

// An empty selection value has no common swatch. Keep the native dialog
// available and normalize typed comma/space-separated triples for OpenRBX.
class ColorField final : public Field<PropertyGridItemColor> {
public:
    using Field::Field;
    void setValue(QString text) override {
        if (text.isEmpty()) PropertyGridItem::setValue({});
        else PropertyGridItemColor::setValue(text);
    }
    bool onDrawItemValue(QPainter& p,QRect rect) override {
        return value().isEmpty() || PropertyGridItemColor::onDrawItemValue(p,rect);
    }
    void onValueChanged(QString text) override;
};

class FileField final : public Field<PropertyGridItem> {
    std::function<void()> browse;
public:
    FileField(QString key,QString path,std::function<void()> pick):Field(key,path),browse(std::move(pick)) {
        setFlags(flags() | PROPERTY_GRID_ITEM_HAS_EXPAND_BUTTON);
    }
    void onInplaceButtonDown(PropertyGridInplaceButton*) override {
        if (!isReadOnly() && browse) browse();
    }
};

class ReferenceField final : public Field<PropertyGridItemEnum> {
    Inspector* pane;
public:
    ReferenceField(Inspector* owner,QString key,int value)
        : Field(key,value),pane(owner) {
        setFlags(flags() | PROPERTY_GRID_ITEM_HAS_EXPAND_BUTTON);
    }
    void onInplaceButtonDown(PropertyGridInplaceButton* button) override {
        if (button->id!=PROPERTY_GRID_EXPAND_BUTTON) {
            PropertyGridItemEnum::onInplaceButtonDown(button);
            return;
        }
        if (!pane->referenceMenu || isReadOnly()) return;
        QSet<int> targets;
        for (int i=0;i<constraints()->count();++i) targets.insert(int(constraints()->at(i)->data));
        pane->referenceMenu(caption(),getEnum(),std::move(targets),
                            m_view->mapToGlobal(inplaceButtonRect(button).bottomLeft()));
    }
};

QStringList components(QString text) {
    static const QRegularExpression delimiters("[,;\\s]+");
    return text.split(delimiters,Qt::SkipEmptyParts);
}

void ColorField::onValueChanged(QString text) {
    Field::onValueChanged(components(text).join("; "));
}

bool vectorValue(const QString& value) {
    if (value.startsWith('"')) return false;
    auto parts=components(value);
    if (parts.size()!=3) return false;
    for (const auto& part:parts) {
        bool ok;
        part.toDouble(&ok);
        if (!ok) return false;
    }
    return true;
}

class VectorField final : public PropertyGridItem {
    QStringList values;
    std::function<bool(QString)> write;
public:
    VectorField(QString key,QStringList parts,std::function<bool(QString)> apply)
        : PropertyGridItem(key,parts.join(", ")),values(parts),write(std::move(apply)) {}
    void onAddChildItem() override {
        PropertyGridItem::onAddChildItem();
        const QString names=values.size()==2?(caption().startsWith("UV ")?"uv":"XY"):"xyz";
        for (int i=0;i<values.size();++i) {
            auto component=new Field<PropertyGridItem>(names.mid(i,1),values[i]);
            component->apply=[this,i](QString value) {
                auto parts=values;
                parts[i]=value.trimmed();
                return apply(parts);
            };
            addChildItem(component);
        }
    }
    void assign(const QStringList& parts) {
        values=parts;
        setValue(values.join(", "));
        for (int i=0;i<values.size();++i) children()[i]->setValue(values[i]);
    }
    bool apply(QStringList parts) {
        if (parts.size()!=values.size() || isReadOnly()) return false;
        for (auto& v:parts) {
            bool ok;
            v.toFloat(&ok);
            if (!ok) return false;
            v=QString::fromStdString(decimal::property(v.toStdString()));
        }
        if (!write(parts.join(' '))) return false;
        assign(parts);
        return true;
    }
    void onValueChanged(QString value) override {
        auto parts=components(value);
        if (!apply(parts)) assign(values);
    }
};
}

void Inspector::begin(QString type,QString name) {
    if (resetReferences) resetReferences();
    for (auto group:grid()->categories()) {
        auto key=currentType+"/"+group->caption();
        if (group->isExpanded()) collapsed.remove(key);
        else collapsed.insert(key);
    }
    currentType=type;
    currentName=name;
    setSelection(type,name);
    resetting=true;
    grid()->beginUpdate(context);
    resetting=false;
}
void Inspector::commitEdit() {
    if (auto item=grid()->selectedItem()) item->onValidateEdit();
}
void Inspector::finish() {
    grid()->endUpdate(context);
}
void Inspector::coordinate(QString key,QString value) {
    if (auto item=dynamic_cast<VectorField*>(grid()->findItem(key))) item->assign(components(value));
}
PropertyGridItem* Inspector::section(const QString& group) {
    auto item=grid()->findItem(group);
    if (!item || !item->isCategory()) {
        item=grid()->addCategory(group);
        if (!collapsed.contains(currentType+"/"+group)) item->expand();
    }
    return item;
}

bool Inspector::cameraReference(const QString& key) const {
    return key=="OpeningCamera" || (currentType=="ObjectValue" && key=="Value" &&
        (currentName=="OpeningCamera" || currentName=="CheckpointCamera"));
}

QSet<int> Inspector::referenceTargets(const QString& property,int current,const Document& doc) const {
    const auto& key=currentType=="ObjectValue" && property=="Value" ? currentName : property;
    QSet<int> targets;
    // Use the linked control's class for the template's GUI bindings.
    // Different scripts use Target for a frame, a screen or a lighting object.
    std::string controlType;
    if (currentType=="ObjectValue" && (key=="Target" || key=="Icon" || key=="ResultIcon" ||
        key=="Glow" || key=="GameplayGui" || key=="Templates")) {
        for (const auto& obj:doc.objects) if (obj.id==current) {
            if (obj.type=="Frame" || obj.type=="ImageLabel" || obj.type=="ScreenGui" || obj.type=="Darkness")
                controlType=obj.type;
            break;
        }
    }
    for (const auto& obj:doc.objects) {
        if (!controlType.empty() && obj.type!=controlType) continue;
        if (key=="Spawn" && obj.type!="SpawnLocation") continue;
        if (currentType=="Sound" && key=="SoundGroup" && obj.type!="SoundGroup") continue;
        if (currentType=="Vector3Value" && key=="PointOrigin" && obj.type!="ObjectValue" &&
            !obj.properties.contains("PointOrigin") && obj.type!="Folder" && !obj.properties.contains("Position")) continue;
        if ((key=="Character" || key=="Listener") && obj.type!="MeshEntity") continue;
        if (key=="Digits" && obj.type!="Script") continue;
        if (key=="UV Animation" && obj.type!="UVAnimation") continue;
        if ((key=="RestFrame" || key=="TakeoffFrame" || key=="RiseFrame" || key=="PeakFrame")
            && obj.type!="ShadowFrame") continue;
        if (key=="Path" && obj.type!="Path") continue;
        if (key=="Log" && (obj.type!="MeshEntity" || !obj.properties.count("BoundsSize") ||
            !obj.properties.count("BoundsOrigin") || !obj.properties.count("Collision") ||
            obj.properties.at("Collision")!="\"Platform\"")) continue;
        if ((key=="Goals" || key=="Entities") && obj.type!="Folder") continue;
        if (cameraReference(property) && (obj.type!="Camera" || !obj.properties.count("Heading"))) continue;
        if (key=="Sac" && obj.type!="MeshPart") continue;
        if (currentType=="Darkness" && key=="Target" && !obj.properties.count("Position")) continue;
        targets.insert(obj.id);
    }
    return targets;
}

void Inspector::reference(QString group,QString key,QString value,const Document& doc) {
    auto item=new ReferenceField(this,key,value.mid(1).toInt());
    auto choices=item->constraints();
    QSet<QString> used;
    QHash<QString,int> counter;
    QHash<int,QString> tiles;
    if (currentType=="ObjectValue" || (currentType=="Sound" && key=="SoundGroup") ||
        (currentType=="Vector3Value" && key=="PointOrigin") ||
        key=="UV Animation" || (key=="Path" && (currentType=="MeshEntity" || currentType=="SpriteBillboard"))) {
        choices->add("(None)",0);
        used.insert("(None)");
    }
    auto targets=referenceTargets(key,item->getEnum(),doc);
    QHash<int,QString> parents;
    if (key=="PointOrigin" || cameraReference(key))
        for (const auto& obj:doc.objects) parents.insert(obj.id,QString::fromStdString(obj.name));
    for (const auto& obj:doc.objects) {
        if (!targets.contains(obj.id)) continue;
        auto name=QString::fromStdString(obj.name);
        if (parents.contains(obj.parent)) name=parents.value(obj.parent)+" / "+name;
        if (obj.type=="GridStack") tiles.insert(obj.id,name);
        if (obj.type=="GridSquare") name=tiles.value(obj.parent)+" / "+name;
        QString label=name;
        int& n=counter[name];
        if (!n) n=1;
        while (used.contains(label)) label=name+tr(" (%1)").arg(++n);
        used.insert(label);
        choices->add(label,obj.id);
    }
    item->apply=[this,choices,key](QString label){
        int i=choices->find(label);
        return !resetting && i>=0 && change && change(key,"@"+QString::number(choices->at(i)->data));
    };
    section(group)->addChildItem(item);
}

void Inspector::numericChoice(QString group,QString key,int index,const QStringList& labels,int first) {
    auto item=new Field<PropertyGridItemEnum>(key,index);
    for (int i=0;i<labels.size();++i) item->constraints()->add(labels[i],i);
    item->apply=[this,labels,key,first](QString text) {
        int i=labels.indexOf(text);
        return i>=0 && !resetting && change && change(key,QString::number(i+first));
    };
    section(group)->addChildItem(item);
}

void Inspector::level(QString key,QString value,const QStringList& files) {
    auto item=new Field<PropertyGridItem>(key,value);
    item->setFlags(PROPERTY_GRID_ITEM_HAS_EDIT|PROPERTY_GRID_ITEM_HAS_COMBO_BUTTON);
    item->constraints()->add("(None)");
    for (const auto& file:files) item->constraints()->add(file);
    item->apply=[this,key](QString text) {
        if (resetting || !change) return false;
        return change(key,text=="(None)"?"\"\"":'"'+text+'"');
    };
    section(tr("Levels"))->addChildItem(item);
}

void Inspector::choice(QString group,QString key,int index,const QStringList& labels) {
    auto item=new Field<PropertyGridItemEnum>(key,index);
    for (int i=0;i<labels.size();++i) item->constraints()->add(labels[i],i);
    item->apply=[this,key,labels](QString text) {
        if (resetting || !change || !labels.contains(text)) return false;
        return change(key,text=="(Default)"?"\"\"":'"'+text+'"');
    };
    section(group)->addChildItem(item);
}

void Inspector::fileField(QString key,QString value) {
    auto item=new FileField(key,value,key=="Model"?browseModel:browseFile);
    item->apply=[this,key](QString text) {
        text=text.trimmed().replace('\\','/');
        if (key=="Model" && text.startsWith("models/",Qt::CaseInsensitive)) text.remove(0,7);
        return !resetting && change && (key!="Model" || !text.isEmpty()) && !text.contains('"') &&
               change(key,'"'+text+'"');
    };
    section("Data")->addChildItem(item);
}

void Inspector::mixed(QString group,QString key,QString example) {
    if (example=="true" || example=="false") {
        auto item=new Field<PropertyGridItemEnum>(key,-1);
        item->constraints()->add("true",1);
        item->constraints()->add("false",0);
        item->apply=[this,key](QString text){return !resetting && change && change(key,text);};
        section(group)->addChildItem(item);
    } else {
        auto item=new Field<PropertyGridItem>(key,QString());
        item->apply=[this,key,quoted=example.startsWith('"')](QString text) {
            return !resetting && change && !text.trimmed().isEmpty() &&
                   change(key,quoted?'"'+text+'"':text);
        };
        section(group)->addChildItem(item);
    }
}

void Inspector::field(QString group,QString key,QString value,bool editable) {
    if (key!="Name") value=QString::fromStdString(decimal::property(value.toStdString()));
    auto write=[this,key](QString text){return !resetting && change && change(key,text);};
    static const QStringList worldModes{"Opaque","Average","Add","Subtract","QuarterAdd"};
    PropertyGridItem* item=nullptr;
    if (value=="true" || value=="false") {
        auto check=new Field<PropertyGridItemBool>(key,value=="true");
        check->setCheckBoxStyle();
        check->apply=[write](QString v){return write(v.toLower());};
        item=check;
    } else if ((currentType!="Script" && key=="Blend") ||
               (key=="BlendMode" && (currentType!="Script" ||
                (value.startsWith('"') && worldModes.contains(value.mid(1,value.size()-2)))))) {
        bool quoted=key=="BlendMode";
        bool gui=quoted && currentType!="Script";
        QStringList modes=gui?QStringList{"Normal","Average","Add","Subtract","QuarterAdd"}:worldModes;
        auto mode=new Field<PropertyGridItemEnum>(key,modes.indexOf(quoted?value.mid(1,value.size()-2):value));
        for (int i=0;i<modes.size();++i) mode->constraints()->add(modes[i],i);
        mode->apply=[write,quoted](QString v){return write(quoted?'"'+v+'"':v);};
        item=mode;
    } else if (key=="Points" && currentType=="Face") {
        auto points=new Field<PropertyGridItemEnum>(key,value.toInt());
        points->constraints()->add("3",3);
        points->constraints()->add("4",4);
        points->apply=write;
        item=points;
    } else if (group=="Corner Colors" || (key=="Color" && value.isEmpty()) ||
               (vectorValue(value) && (key=="ClearColor" || key=="Tint" || key=="ImageTint" || key=="Color" || key=="EndColor" ||
               key=="Ambient" || key=="DiveAmbient" || key=="LightColor" || key=="OuterColor" || key=="InnerColor"))) {
        auto color=new ColorField(key);
        color->setValue(components(value).join("; "));
        color->apply=[write](QString text){
            auto colors=components(text);
            if (colors.size()!=3) return false;
            for (auto part:colors) {
                bool valid;
                if (part.toUInt(&valid)>255 || !valid) return false;
            }
            return write(colors.join(' '));
        };
        item=color;
    } else if (editable && !value.startsWith('"') && components(value).size()==4 &&
               (key=="Position" || key=="Size" || key=="GatherTarget")) {
        item=new GuiDimensionField(key,components(value),write);
    } else if (key=="AnchorPoint" || key=="ReferenceSize" || key.startsWith("UV ") ||
               (editable && key!="Name" && vectorValue(value))) {
        item=new VectorField(key,components(value),write);
    } else {
        bool quoted=value.length()>=2 && value.startsWith('"') && value.endsWith('"');
        auto text=new Field<PropertyGridItem>(key,quoted?value.mid(1,value.size()-2):value);
        text->apply=[write,quoted](QString v){return write(quoted?'"'+v+'"':v);};
        item=text;
    }
    item->setReadOnly(!editable);
    section(group)->addChildItem(item);
}
