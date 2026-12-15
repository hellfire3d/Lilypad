#include "settings.h"
#include "viewport.h"
#include "Dialog.h"
#include "ReportControl.h"
#include "SplitterPane.h"
#include "StudioGrid.h"
#include <QHeaderView>
#include <QMessageBox>
#include <QSettings>
#include <QSplitter>

namespace {
class CSettingsExplorer final : public ReportControl {
public:
    explicit CSettingsExplorer(QWidget*);
};

class RenderField final : public PropertyGridItemEnum {
    Viewport* view;
    RenderOptions& options;
    int& selection;
public:
    RenderField(Viewport* view,RenderOptions& options,int& selection,const char* name,QStringList choices)
        : PropertyGridItemEnum(name,selection),view(view),options(options),selection(selection) {
        for (int i=0;i<choices.size();++i) constraints()->add(choices[i],i);
    }
    void onValueChanged(QString value) override {
        PropertyGridItemEnum::onValueChanged(value);
        selection=getEnum();
        view->previewRendering(options);
    }
};

class CSettingsDialog final : public CDialog {
    QSplitter* m_splitter=nullptr;
    CSettingsExplorer* m_explorer=nullptr;
    PropertyGrid* m_grid=nullptr;
    Viewport* view;
    RenderOptions options=RenderOptions::load();
    bool OnInitDialog() override;
    void OnCommand(int id) override;
    void bindPreferences();
public:
    CSettingsDialog(QWidget* parent,Viewport* view);
};
#include "StudioSettings.inc"

CSettingsDialog::CSettingsDialog(QWidget* parent,Viewport* view)
    : CDialog(settingsTemplateId,parent),view(view) {}

void CSettingsDialog::bindPreferences() {
    auto rendering=new QTreeWidgetItem(m_explorer,{"Rendering"});
    m_explorer->setCurrentItem(rendering);
    auto general=m_grid->addCategory("General");
    auto add=[&](int& setting,const char* name,QStringList choices) {
        general->addChildItem(new RenderField(view,options,setting,name,choices));
    };
    add(options.occlusion,"Ambient Occlusion",{"Off","Low","Medium","High"});
    add(options.shadows,"Directional Shadows",{"Off","Sharp","Soft"});
    add(options.facets,"Faceted Lighting",{"Off","Natural","Warm"});
    add(options.detail,"Texture Detail",{"Original","Reduced","Flat"});
    add(options.modelInterpolation,"Model Interpolation",{"Per Mesh","Off","On"});
    general->expand();
    m_grid->refreshContent();
}

void CSettingsDialog::OnCommand(int id) {
    if (id==resetControlId || id==IDOK) {
        QSettings settings;
        auto saved=id==IDOK?options:RenderOptions{};
        settings.beginGroup("Rendering");
        settings.setValue("AmbientOcclusion",saved.occlusion);
        settings.setValue("DirectionalShadows",saved.shadows);
        settings.setValue("FacetedLighting",saved.facets);
        settings.setValue("TextureDetail",saved.detail);
        settings.setValue("ModelInterpolation",saved.modelInterpolation);
        settings.sync();
        if (settings.status()!=QSettings::NoError) {
            QMessageBox::warning(this,"Settings","Could not save rendering preferences.");
            return;
        }
        EndDialog(IDOK);
    } else CDialog::OnCommand(id);
}
}

void showSettings(QWidget* parent,Viewport* view) {
    CSettingsDialog(parent,view).DoModal();
    view->previewRendering(RenderOptions::load());
}
