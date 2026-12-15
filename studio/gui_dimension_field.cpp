#include "gui_dimension_field.h"
#include "decimal.h"
#include <QRegularExpression>
#include <cmath>

namespace {
class Part final : public PropertyGridItem {
    std::function<void(QString)> change;
public:
    Part(QString key,std::function<void(QString)> edit):PropertyGridItem(key),change(std::move(edit)) {}
    void onValueChanged(QString value) override {change(value);}
};
}

GuiDimensionField::GuiDimensionField(QString key,QStringList values,std::function<bool(QString)> apply)
    :PropertyGridItem(key),parts(std::move(values)),write(std::move(apply)) {}

void GuiDimensionField::onAddChildItem() {
    PropertyGridItem::onAddChildItem();
    for (int i:{0,2}) {
        auto axis=addChildItem(new Part(i?"Y":"X",[this,i](QString text){edit(i,2,text);}));
        for (int j:{i,i+1})
            axis->addChildItem(new Part(j==i?"Scale":"Offset",[this,j](QString text){edit(j,1,text);}));
    }
    sync();
}

void GuiDimensionField::sync() {
    for (int i:{0,2}) {
        auto axis=children()[i/2];
        axis->setValue("{"+parts[i]+", "+parts[i+1]+"}");
        axis->children()[0]->setValue(parts[i]);
        axis->children()[1]->setValue(parts[i+1]);
    }
    setValue(children()[0]->value()+", "+children()[1]->value());
}

void GuiDimensionField::edit(int first,int count,QString text) {
    static const QRegularExpression separators("[{},;\\s]+");
    auto input=text.split(separators,Qt::SkipEmptyParts);
    if (count==4 && input.size()==1) {
        auto n=input.first();
        if (std::abs(n.toDouble())<=1) input={n,"0",n,"0"};
        else input={"0",n,"0",n};
    }
    auto next=parts;
    bool valid=!isReadOnly() && input.size()==count;
    for (int i=0;valid && i<count;++i) {
        const auto n=input[i].toDouble(&valid);
        valid=valid && std::isfinite(n) && ((first+i)%2==0 || std::trunc(n)==n);
        if (valid) next[first+i]=QString::fromStdString(decimal::number(n));
    }
    if (valid && write(next.join(' '))) parts=next;
    sync();
}
