#pragma once
#include <QStringList>

// Lua line numbers are one-based. Only a contiguous block of documentation
// directly above a declaration belongs to that member.
inline QString scriptHelp(const QStringList& lines,int declaration) {
    QStringList summary;
    for (int i=declaration-2;i>=0 && i<lines.size();--i) {
        auto line=lines.at(i).trimmed();
        if (!line.startsWith("--- ")) break;
        summary.prepend(line.mid(4).trimmed());
    }
    return summary.empty()?QString():summary.join(' ')+" ";
}
