#include "studio.h"
#include "Dialog.h"
#include "Resources.h"
#include "icons.h"
#include <QCheckBox>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QShortcut>
#include <QStatusBar>
#include <QTabWidget>

namespace {
// Reuse OpenRBX ScintillaDocView.cpp's modeless Find template and controls.
class ScriptFind final : public CDialog {
    enum { FindDialog=101, Help=1038, WholeWord=1040, MatchCase=1041,
           Expression=1042, Up=1056, Down=1057, Query=1152 };
    QTabWidget* tabs;
    QLineEdit* query;
    QPlainTextEdit* editor() const {
        return qobject_cast<QPlainTextEdit*>(tabs->currentWidget());
    }
    void OnOK() override {search(false);}
public:
    ScriptFind(Studio* owner,QTabWidget* pages):CDialog(FindDialog,owner),tabs(pages),
        query(qobject_cast<QLineEdit*>(GetDlgItem(Query))) {
        GetDlgItem(Help)->hide();
        GetDlgItem(Expression)->hide();
        qobject_cast<QRadioButton*>(GetDlgItem(Down))->setChecked(true);
        query->setMaxLength(127);
        GetDlgItem(IDOK)->setEnabled(false);
        connect(query,&QLineEdit::textChanged,this,[this](const QString& text){
            setWindowTitle(caption());
            GetDlgItem(IDOK)->setEnabled(!text.isEmpty());
        });
        new QShortcut(QKeySequence::Find,this,[this]{query->setFocus();query->selectAll();});
        new QShortcut(QKeySequence(Qt::Key_F3),this,[this]{search(false);});
        new QShortcut(QKeySequence(Qt::SHIFT|Qt::Key_F3),this,[this]{search(true);});
    }

    void openFind() {
        auto page=editor();
        if (!page) return;
        auto selected=page->textCursor().selectedText();
        if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator))
            query->setText(selected);
        if (!isVisible()) {
            auto resource=Resources::dialog(FindDialog);
            setFramePosition(page->mapToGlobal(MapDialogRect(resource->x,resource->y,0,0).topLeft()));
            show();
        }
        raise();
        activateWindow();
        query->setFocus();
        query->selectAll();
    }

    void search(bool reverse) {
        auto page=editor();
        if (!page) return;
        if (query->text().isEmpty()) {openFind();return;}
        QTextDocument::FindFlags options;
        if (qobject_cast<QCheckBox*>(GetDlgItem(WholeWord))->isChecked()) options|=QTextDocument::FindWholeWords;
        if (qobject_cast<QCheckBox*>(GetDlgItem(MatchCase))->isChecked()) options|=QTextDocument::FindCaseSensitively;
        bool backward=qobject_cast<QRadioButton*>(GetDlgItem(Up))->isChecked()!=reverse;
        if (backward) options|=QTextDocument::FindBackward;
        auto document=page->document();
        auto cursor=page->textCursor();
        auto match=document->find(query->text(),backward?cursor.selectionStart():cursor.selectionEnd(),options);
        if (match.isNull()) match=document->find(query->text(),backward?document->characterCount()-1:0,options);
        auto status=static_cast<Studio*>(parentWidget())->statusBar();
        if (match.isNull()) {
            setWindowTitle(caption()+tr(" — No matches"));
            status->showMessage(tr("No matches in this script."),3000);
            return;
        }
        setWindowTitle(caption());
        status->showMessage(tr("Found on line %1").arg(match.blockNumber()+1),3000);
        page->setTextCursor(match);
        page->ensureCursorVisible();
        auto rect=page->cursorRect();
        if (isVisible() && frameGeometry().contains(page->viewport()->mapToGlobal(rect.center()))) {
            auto area=page->viewport();
            int y=rect.center().y()<area->height()/2?area->height()-frameGeometry().height():0;
            move(area->mapToGlobal(QPoint(0,y)));
        }
    }
};
}

void Studio::scriptActions(QMenu* edit) {
    auto dialog=new ScriptFind(this,tabs);
    auto find=edit->addAction(silk("find"),"&Find...",QKeySequence::Find,dialog,&ScriptFind::openFind);
    auto next=edit->addAction("Find &Next",QKeySequence(Qt::Key_F3),dialog,[dialog]{dialog->search(false);});
    auto previous=edit->addAction("Find Previous",QKeySequence(Qt::SHIFT|Qt::Key_F3),dialog,[dialog]{dialog->search(true);});
    lineNumbers=edit->addMenu("Script")->addAction("Display &Line Numbers");
    lineNumbers->setCheckable(true);
    lineNumbers->setChecked(true);
    auto update=[this,dialog,find,next,previous] {
        bool enabled=activeScript()!=nullptr;
        for (auto action:{find,next,previous,lineNumbers}) action->setEnabled(enabled);
        if (!enabled) dialog->hide();
    };
    connect(tabs,&QTabWidget::currentChanged,this,update);
    update();
}
