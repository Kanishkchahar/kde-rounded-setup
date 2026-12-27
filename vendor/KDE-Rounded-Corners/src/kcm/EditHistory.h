#pragma once
#include <QJsonObject>
#include <QList>

namespace ShapeCorners {
// Keep history local to the active editing session and independent of disk saves.
class EditHistory {
public:
    void reset(const QJsonObject &initial) { entries = {initial}; cursor = 0; }
    void record(const QJsonObject &value)
    {
        if (entries.isEmpty() || entries[cursor] == value) return;
        entries.resize(cursor + 1);
        entries.append(value);
        if (entries.size() > 100) entries.removeFirst();
        cursor = entries.size() - 1;
    }
    bool canUndo() const { return cursor > 0; }
    bool canRedo() const { return cursor + 1 < entries.size(); }
    QJsonObject step(int delta)
    {
        cursor = qBound(0, cursor + delta, int(entries.size()) - 1);
        return entries.value(cursor);
    }
private:
    QList<QJsonObject> entries;
    int cursor = 0;
};
}
