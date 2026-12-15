#pragma once
#include <QListWidget>
#include <QStyle>

inline QListWidget* assetGrid(QWidget* owner) {
    auto list=new QListWidget(owner);
    list->setViewMode(QListView::IconMode);
    list->setMovement(QListView::Static);
    list->setResizeMode(QListView::Adjust);
    int side=owner->style()->pixelMetric(QStyle::PM_LargeIconSize)*2;
    list->setIconSize({side,side});
    list->setGridSize({side+owner->fontMetrics().height()*2,side+owner->fontMetrics().height()*2});
    list->setUniformItemSizes(true);
    return list;
}
