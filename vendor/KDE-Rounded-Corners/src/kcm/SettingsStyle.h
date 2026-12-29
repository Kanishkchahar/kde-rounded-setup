// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QCheckBox>
#include <QIcon>
#include <QVBoxLayout>

namespace ShapeCorners {
enum class Symbol {
    Blur,
    Windows,
    Notification,
    Menu,
    Looks,
    Corners,
    Borders,
    Rules,
    Speed,
    Saved,
    Undo,
    Redo,
    Adjust,
    Back,
    Search,
    Expand,
    Play,
    Download,
    Upload,
    Home,
    Recent,
    Trash,
    Folder,
    Photo
};

QIcon symbol(Symbol id);
QColor accentInk(const QPalette &palette);
QString settingsStyle(const QPalette &palette);

// The two groups share a row only when both fit in the editor viewport.
class SettingsPair final : public QWidget {
public:
    explicit SettingsPair(QWidget *parent = nullptr);
    QVBoxLayout *addGroup(Symbol icon, const QString &title, QHBoxLayout **heading = nullptr);
    QSize minimumSizeHint() const override;
protected:
    void resizeEvent(QResizeEvent *event) override;
private:
    QBoxLayout *groups;
};

// Keep QCheckBox's keyboard, accessibility, and KConfig bindings.
class SettingSwitch final : public QCheckBox {
public:
    explicit SettingSwitch(const QString &text, QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
    void paintEvent(QPaintEvent *) override;
};
}
