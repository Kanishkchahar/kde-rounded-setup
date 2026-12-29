// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QCheckBox>
#include <QIcon>

namespace ShapeCorners {
enum class Symbol {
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
