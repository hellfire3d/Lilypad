#include "lua_editor.h"
#include <QAction>
#include <QMouseEvent>
#include <QPainter>
#include <QTextBlock>
#include <QTextLayout>

LuaEditor::LuaEditor(QAction* lineNumbers):numbers(new QWidget(this)) {
    // OpenRBX ScriptDoc.cpp sets the default font and margin 0.
    setFont(QFont("Verdana",9));
    setLineWrapMode(NoWrap);
    numbers->installEventFilter(this);
    numbers->setVisible(lineNumbers->isChecked());
    connect(lineNumbers,&QAction::toggled,this,[this](bool show){
        numbers->setVisible(show);
        layoutNumbers();
    });
    connect(this,&QPlainTextEdit::blockCountChanged,this,&LuaEditor::layoutNumbers);
    connect(this,&QPlainTextEdit::updateRequest,this,[this](QRect rect,int dy){
        if (dy) numbers->scroll(0,dy);
        else numbers->update(0,rect.y(),numbers->width(),rect.height());
    });
    layoutNumbers();
}

void LuaEditor::layoutNumbers() {
    int digits=QString::number(blockCount()).size();
    int width=std::max(32.0,fontMetrics().horizontalAdvance('9')*digits+document()->documentMargin()*2.0);
    if (numbers->isHidden()) width=0;
    if (viewportMargins().left()!=width) setViewportMargins(width,0,0,0);
    auto area=viewport()->geometry();
    numbers->setGeometry(area.left()-width,area.top(),width,area.height());
    numbers->update();
}

void LuaEditor::resizeEvent(QResizeEvent* event) {
    QPlainTextEdit::resizeEvent(event);
    layoutNumbers();
}

void LuaEditor::paintNumbers() {
    QPainter painter(numbers);
    painter.fillRect(numbers->rect(),palette().window());
    painter.setPen(palette().windowText().color());
    auto right=numbers->width()-document()->documentMargin();
    for (auto block=firstVisibleBlock();block.isValid();block=block.next()) {
        auto top=blockBoundingGeometry(block).translated(contentOffset()).top();
        if (top>=numbers->height()) break;
        if (!block.isVisible() || !block.layout()->lineCount()) continue;
        auto label=QString::number(block.blockNumber()+1);
        auto line=block.layout()->lineAt(0);
        painter.drawText(QPointF(right-fontMetrics().horizontalAdvance(label),top+line.y()+line.ascent()),label);
    }
}

bool LuaEditor::eventFilter(QObject* sender,QEvent* event) {
    if (sender==numbers) {
        if (event->type()==QEvent::Paint) {paintNumbers();return true;}
        if (event->type()==QEvent::MouseButtonPress) {
            auto mouse=static_cast<QMouseEvent*>(event);
            if (mouse->button()==Qt::LeftButton) {
                auto cursor=cursorForPosition({0,mouse->position().toPoint().y()});
                cursor.select(QTextCursor::LineUnderCursor);
                setTextCursor(cursor);
                setFocus();
                return true;
            }
        }
    }
    return QPlainTextEdit::eventFilter(sender,event);
}
