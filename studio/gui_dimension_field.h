#pragma once
#include "StudioGrid.h"
#include <functional>

// Property grid hierarchy for UDim2. Each axis can also be edited as a pair.
class GuiDimensionField final : public PropertyGridItem {
    QStringList parts;
    std::function<bool(QString)> write;
    void edit(int first,int count,QString text);
    void sync();
    void onAddChildItem() override;
public:
    GuiDimensionField(QString key,QStringList parts,std::function<bool(QString)> apply);
    void onValueChanged(QString text) override {edit(0,4,text);}
};
