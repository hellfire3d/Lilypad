#pragma once
#include <QPlainTextEdit>

class LuaEditor final : public QPlainTextEdit {
    QWidget* numbers;
    void resizeEvent(QResizeEvent*) override;
    bool eventFilter(QObject*,QEvent*) override;
    void layoutNumbers();
    void paintNumbers();
public:
    explicit LuaEditor(QAction* lineNumbers);
};
