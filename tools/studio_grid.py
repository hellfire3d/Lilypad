"""Extract the renderer-independent Qt property controls from the pinned Studio.

Keep the upstream grid, editor controls, sorting, splitter and painting code.
Only the reflection adapter and selection provider depend on the RBX engine.
"""
from pathlib import Path


def generate(directory: Path):
    def read(name):
        return (directory / name).read_text("utf-8")

    def write(name, text):
        path = directory / name
        if not path.exists() or read(name) != text:
            path.write_bytes(text.encode("utf-8"))

    def omit(text, start, end):
        a = text.index(start)
        return text[:a] + text[text.index(end, a):]

    # Keep the original dialog layout. Only the reflected settings service
    # and its listeners are replaced by Lilypad's local preferences.
    dialog = read("SettingsDialog.cpp")
    init = dialog[dialog.index("bool CSettingsDialog::OnInitDialog()"):]
    init = omit(init, "m_explorer->setRoot(", "m_splitter->setGeometry(")
    init = init.replace("new CSettingsPropGrid(nullptr)", "new PropertyGrid(nullptr)")
    init = init.replace("m_splitter->show();", "m_splitter->show();\n\tbindPreferences();")
    explorer = dialog[dialog.index("CSettingsExplorer::CSettingsExplorer"):dialog.index("connect(this, &QTreeWidget")]
    constants = dialog[dialog.index("static const unsigned settingsTemplateId"):dialog.index("void CSettingsPropGrid::")]
    constants = omit(constants, "static const unsigned editSettingsWarningStringId", "static const int placeholderControlId")
    write("StudioSettings.inc", "// Adapted from OpenRBX Studio SettingsDialog.cpp.\n"
          + constants + explorer.rstrip() + "\n}\n" + init)

    header = omit(read("PropGrid.h"), '#include "ActiveDocView.h"', '#include <QColor>')
    header = omit(header, 'class CPropertyGridItemBrickColor :', 'class PropertyGridInplaceEdit :')
    header = omit(header, 'class CPropGrid :', 'class PropertiesPane :')
    header = header.replace('CDataModelPropGrid* m_grid;', 'PropertyGrid* m_grid;')
    header = header.replace('explicit PropertiesPane(QWidget* parent = nullptr);', '''
    explicit PropertiesPane(QWidget* parent = nullptr);
    PropertyGrid* grid() const { return m_grid; }
    void setSelection(const QString& type, const QString& name);''')
    write("StudioGrid.h", header)

    cpp = read("PropGrid.cpp")
    cpp = cpp[cpp.index('#include <QApplication>'):]
    cpp = omit(cpp, 'static QString brickColorName(', 'PropertyGridInplaceEdit::PropertyGridInplaceEdit(')
    cpp = omit(cpp, 'template <>\nbool XItem<bool,', 'PropertiesPane::PropertiesPane(')
    cpp = cpp.replace('new CDataModelPropGrid(this)', 'new PropertyGrid(this)')
    cpp = cpp.replace('m_grid->ActiveDocView::refresh();', '')
    caption = read("SelectionCaption.cpp")
    paint = caption[caption.index("void CSelectionCaption::paintEvent"):caption.index("void CSelectionCaption::resizeEvent")]
    write("StudioGrid.cpp", '''// Adapted from OpenRBX Studio PropGrid.cpp and SelectionCaption.cpp.
#include "StudioGrid.h"
#include "CommandIds.h"
#include "ImageManager.h"
#include "Resources.h"
#include "SystemColorDialog.h"
#include "WhidbeyStyle.h"
#include <QPainter>

class CSelectionCaption final : public QWidget {
public:
    using QWidget::QWidget;
    QString m_caption;
    bool m_captionDrawn = true;
    void paintEvent(QPaintEvent*) override;
};

void PropertiesPane::setSelection(const QString& type, const QString& name) {
    m_caption->m_caption = QString::asprintf(Resources::string(180).toLocal8Bit().constData(),
                                             qUtf8Printable(type), qUtf8Printable(name));
    m_caption->update();
}
''' + caption[caption.index("static const int textRectPadding"):caption.index("CSelectionCaption::CSelectionCaption")] + paint + cpp)
