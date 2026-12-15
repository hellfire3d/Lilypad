#include "explorer_drag.h"
#include "TreeWidget.h"
#include <QDrag>
#include <QDragMoveEvent>
#include <QMimeData>
#include <QPainter>

namespace {
// OpenRBX RobloxTreeCtrl.cpp highlights the target's label and hides
// the other selection highlights for the duration of the hover.
class DropDelegate final : public TreeItemDelegate {
public:
    using TreeItemDelegate::TreeItemDelegate;
    QPersistentModelIndex target;
    void initStyleOption(QStyleOptionViewItem* option,const QModelIndex& index) const override {
        TreeItemDelegate::initStyleOption(option,index);
        if (!target.isValid()) return;
        if (index==target) option->state|=QStyle::State_Selected|QStyle::State_Active;
        else option->state&=~QStyle::State_Selected;
    }
};

class ExplorerTree final : public TreeWidget {
    std::function<bool(int,bool)> move;
    DropDelegate* delegate=new DropDelegate(this);
    QPoint press;
    int hovered=-1;
    int destination=-1;

    QTreeWidgetItem* hit(QPoint point) const {
        auto item=itemAt(point);
        return item && point.x()>=visualItemRect(item).left() &&
               point.x()<=itemLabelRect(item).right()?item:nullptr;
    }
    void hover(QTreeWidgetItem* item) {
        int index=item?item->data(0,Qt::UserRole).toInt():-1;
        if (hovered==index) return;
        hovered=index;
        delegate->target=index>=0 && move(index,true)?indexFromItem(item):QModelIndex();
        viewport()->update();
    }
    void mousePressEvent(QMouseEvent* event) override {
        press=event->position().toPoint();
        TreeWidget::mousePressEvent(event);
    }
    void startDrag(Qt::DropActions) override {
        auto item=hit(press);
        if (!item || !item->isSelected()) return;
        // SelectionTreeCtrl.cpp createDragImage uses the original tree
        // label metrics, decoration and a half-opacity copy of the row.
        auto cell=visualItemRect(item),label=itemLabelRect(item);
        int offset=label.left()-cell.left();
        QPixmap pixmap(offset+label.width(),cell.height());
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setOpacity(.5);
        painter.setFont(font());
        painter.setPen(palette().color(QPalette::Text));
        item->icon(0).paint(&painter,QRect((offset-iconSize().width())/2,
                            (cell.height()-iconSize().height())/2,iconSize().width(),iconSize().height()));
        painter.drawText(QRect(offset,0,label.width(),cell.height()),Qt::AlignCenter|Qt::TextSingleLine,item->text(0));
        painter.end();
        QDrag drag(this);
        auto data=new QMimeData;
        data->setData("application/x-lilypad-tree",{});
        drag.setMimeData(data);
        drag.setPixmap(pixmap);
        drag.setHotSpot(press-cell.topLeft());
        destination=-1;
        setAutoScroll(true);
        auto result=drag.exec(Qt::MoveAction);
        setAutoScroll(false);
        hover(nullptr);
        if (result==Qt::MoveAction && destination>=0) move(destination,false);
    }
    void dragEnterEvent(QDragEnterEvent* event) override {
        if (event->source()==this) event->acceptProposedAction();
        else event->ignore();
    }
    void dragMoveEvent(QDragMoveEvent* event) override {
        if (event->source()!=this) {event->ignore();return;}
        TreeWidget::dragMoveEvent(event);
        hover(hit(event->position().toPoint()));
        if (delegate->target.isValid()) event->acceptProposedAction();
        else event->ignore();
    }
    void dragLeaveEvent(QDragLeaveEvent* event) override {
        TreeWidget::dragLeaveEvent(event);
        hover(nullptr);
        event->accept();
    }
    void dropEvent(QDropEvent* event) override {
        if (event->source()!=this) {event->ignore();return;}
        hover(hit(event->position().toPoint()));
        if (!delegate->target.isValid()) {event->ignore();return;}
        destination=hovered;
        event->acceptProposedAction();
    }
public:
    explicit ExplorerTree(std::function<bool(int,bool)> callback):move(std::move(callback)) {
        setItemDelegate(delegate);
        setDragDropMode(InternalMove);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(false);
    }
};
}

TreeWidget* createExplorerTree(std::function<bool(int,bool)> move) {
    return new ExplorerTree(std::move(move));
}
