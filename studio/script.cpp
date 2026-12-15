#include "studio.h"
#include "lua_editor.h"
#include <QSyntaxHighlighter>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QTabWidget>
#include <QStatusBar>
#include <QTextBlock>
#include <QTimer>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

// ScriptDoc.cpp uses Verdana 9 and the Scintilla Lua palette.
class Highlight final : public QSyntaxHighlighter {
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;
    void highlightBlock(const QString& text) override {
        static const QRegularExpression tokens(
            R"lua((--.*)|("[^"\\]*(?:\\.[^"\\]*)*"|'[^'\\]*(?:\\.[^'\\]*)*')|(\b(?:0[xX][\da-fA-F]+|\d+\.?\d*)\b)|\b(?:and|break|do|else|elseif|end|false|for|function|if|in|local|nil|not|or|repeat|return|then|true|until|while)\b)lua");
        auto matches=tokens.globalMatch(text);
        while (matches.hasNext()) {
            auto m=matches.next();
            auto color=m.hasCaptured(1)?QColor(0,128,0):m.hasCaptured(2)?QColor(128,0,128):
                       m.hasCaptured(3)?QColor(0,128,128):QColor(0,0,128);
            setFormat(m.capturedStart(),m.capturedLength(),color);
        }
    }
};

QPlainTextEdit* Studio::activeScript() const {
    return qobject_cast<QPlainTextEdit*>(tabs->currentWidget());
}

void Studio::showScriptLine(int index,int line) {
    editScript(index);
    auto editor=activeScript();
    auto block=editor->document()->findBlockByNumber(std::clamp(line,1,editor->blockCount())-1);
    QTextCursor cursor(block);
    cursor.select(QTextCursor::LineUnderCursor);
    editor->setTextCursor(cursor);
    editor->centerCursor();
    editor->setFocus();
}

void Studio::reportFailure(const std::exception& ex) {
    lastError=QString::fromUtf8(ex.what());
    statusBar()->showMessage(lastError.section('\n',0,0));
    auto fault=dynamic_cast<const ScriptError*>(&ex);
    if (!fault) return;
    // A tick can fail inside paintGL. Switch tabs after painting has unwound.
    QTimer::singleShot(0,this,[this,id=fault->script,line=fault->line,path=file,message=lastError] {
        if (file!=path || lastError!=message) return;
        for (int i=0;i<int(doc.objects.size());++i) {
            const auto& obj=doc.objects[i];
            if (obj.id!=id || obj.type!="Script") continue;
            revealReference(obj.id,false);
            showScriptLine(i,line);
            statusBar()->showMessage(message.section('\n',0,0));
            return;
        }
    });
}

bool Studio::checkScripts(bool beforePlay) {
    std::unique_ptr<lua_State,decltype(&lua_close)> state(luaL_newstate(),lua_close);
    lastError.clear();
    if (!state) {
        lastError=tr("Cannot allocate the Lua compiler.");
        statusBar()->showMessage(lastError);
        return false;
    }
    int count=0;
    for (int index=0;index<int(doc.objects.size());++index) {
        const auto& obj=doc.objects[index];
        if (obj.type!="Script") continue;
        if (beforePlay && obj.properties.contains("Enabled") && obj.properties.at("Enabled")=="false") continue;
        ++count;
        // A fixed chunk name keeps diagnostics independent of duplicate script names.
        QString error;
        if (obj.script.starts_with('\x1b')) error=tr("1: Expected Lua source");
        else if (luaL_loadbuffer(state.get(),obj.script.data(),obj.script.size(),"=Script"))
            error=QString::fromUtf8(lua_tostring(state.get(),-1));
        else {
            lua_pop(state.get(),1);
            continue;
        }
        if (error.startsWith("Script:")) error.remove(0,7);
        revealReference(doc.objects[index].id,false);
        showScriptLine(index,error.section(':',0,0).toInt());
        lastError=QString::fromStdString(obj.name)+":"+error;
        statusBar()->showMessage(lastError);
        return false;
    }
    if (!beforePlay) statusBar()->showMessage(tr("Checked %1 scripts. No Lua syntax errors.").arg(count),5000);
    return true;
}

void Studio::editScript(int index) {
    for (int i=0;i<tabs->count();i++) {
        if (tabs->widget(i)->property("index").toInt()==index && tabs->widget(i)->property("index").isValid()) {
            tabs->setCurrentIndex(i);
            return;
        }
    }
    auto& obj=doc.objects[index];
    auto* editor=new LuaEditor(lineNumbers);
    editor->setProperty("index",index);
    editor->setPlainText(QString::fromStdString(obj.script));
    new Highlight(editor->document());
    connect(editor,&QPlainTextEdit::textChanged,this,[this,editor]{
        auto& script=doc.objects.at(editor->property("index").toInt()).script;
        auto text=editor->toPlainText().toStdString();
        if (text==script) return;
        script=std::move(text);
        scriptChanged=true;
        setWindowModified(true);
        updateTitle();
    });
    tabs->addTab(editor,QString::fromStdString(obj.name));
    tabs->setCurrentWidget(editor);
    editor->setFocus();
}
