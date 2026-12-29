// SPDX-License-Identifier: GPL-2.0-or-later
#include "SettingsStyle.h"
#include <QApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QLabel>
#include <QFrame>
#include <cmath>

namespace ShapeCorners {
namespace {
QColor mix(QColor a, QColor b, double weight)
{
    return QColor::fromRgbF(std::lerp(a.redF(), b.redF(), weight), std::lerp(a.greenF(), b.greenF(), weight),
        std::lerp(a.blueF(), b.blueF(), weight));
}

// Use the same strokes and palette in Breeze, third-party themes and the preview.
class LineIcon final : public QIconEngine {
public:
    explicit LineIcon(Symbol id)
        : id(id)
    {
    }
    QIconEngine *clone() const override { return new LineIcon(id); }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap result(size);
        result.fill(Qt::transparent);
        QPainter p(&result);
        paint(&p, result.rect(), mode, state);
        return result;
    }
    void paint(QPainter *p, const QRect &r, QIcon::Mode mode, QIcon::State state) override
    {
        const auto palette = qApp->palette();
        auto ink = palette.windowText().color();
        if (mode == QIcon::Disabled)
            ink.setAlpha(95);
        else if (state == QIcon::On || mode == QIcon::Selected)
            ink = accentInk(palette);
        p->save();
        p->translate(r.topLeft());
        p->scale(r.width() / 24., r.height() / 24.);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(QPen(ink, 1.75, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        auto line = [p](QPolygonF points) { p->drawPolyline(points); };
        auto box = [p](int x, int y, int w, int h, int radius = 3) {
            p->drawRoundedRect(QRectF(x, y, w, h), radius, radius);
        };
        auto circle = [p](int x, int y, int radius) { p->drawEllipse(QPointF(x, y), radius, radius); };
        switch (id) {
        case Symbol::Blur:
            circle(12,12,9);
            for (int x : {5,8,11,14,17})
                for (int y = 12; y <= 19; y += 3)
                    if ((x-12)*(x-12)+(y-12)*(y-12) < 60)
                        p->drawPoint(QPointF(x,y));
            break;
        case Symbol::Windows:
            box(3, 4, 18, 16);
            line({ { 3, 9 }, { 21, 9 } });
            break;
        case Symbol::Notification: {
            QPainterPath bell;
            bell.moveTo(5, 12);
            bell.cubicTo(5, 0, 19, 0, 19, 12);
            bell.lineTo(21, 17);
            bell.lineTo(3, 17);
            bell.closeSubpath();
            p->drawPath(bell);
            line({ { 10, 20 }, { 11, 21 }, { 13, 21 }, { 14, 20 } });
            break;
        }
        case Symbol::Menu:
            box(3, 3, 18, 18);
            for (int y : { 8, 12, 16 })
                line({ { 7., double(y) }, { 17., double(y) } });
            break;
        case Symbol::Looks:
            line({ { 2, 7 }, { 12, 2 }, { 22, 7 }, { 12, 12 }, { 2, 7 } });
            line({ { 2, 12 }, { 12, 17 }, { 22, 12 } });
            line({ { 2, 17 }, { 12, 22 }, { 22, 17 } });
            break;
        case Symbol::Corners:
            p->drawArc(QRectF(4, 4, 24, 24), 90 * 16, 90 * 16);
            line({ { 4, 16 }, { 4, 21 } });
            line({ { 16, 4 }, { 21, 4 } });
            circle(17, 17, 2);
            break;
        case Symbol::Borders:
            box(3, 3, 18, 18, 5);
            box(7, 7, 10, 10, 2);
            break;
        case Symbol::Rules:
            for (int x : { 3, 14 })
                for (int y : { 3, 14 })
                    box(x, y, 7, 7, 2);
            break;
        case Symbol::Speed:
            p->drawArc(QRectF(2, 5, 20, 20), -23 * 16, 226 * 16);
            line({ { 12, 15 }, { 17, 10 } });
            circle(12, 15, 1);
            break;
        case Symbol::Saved:
            line({ { 5, 21 }, { 5, 4 }, { 6, 3 }, { 18, 3 }, { 19, 4 }, { 19, 21 }, { 12, 16 }, { 5, 21 } });
            break;
        case Symbol::Redo:
        case Symbol::Undo: {
            if (id == Symbol::Redo) {
                p->translate(24, 0);
                p->scale(-1, 1);
            }
            QPainterPath arrow;
            arrow.moveTo(4, 9);
            arrow.lineTo(14, 9);
            arrow.cubicTo(22, 9, 22, 20, 14, 20);
            arrow.lineTo(10, 20);
            p->drawPath(arrow);
            line({ { 9, 4 }, { 4, 9 }, { 9, 14 } });
            break;
        }
        case Symbol::Adjust:
            line({ { 3, 7 }, { 6, 7 } });
            circle(9, 7, 3);
            line({ { 12, 7 }, { 21, 7 } });
            line({ { 3, 17 }, { 12, 17 } });
            circle(15, 17, 3);
            line({ { 18, 17 }, { 21, 17 } });
            break;
        case Symbol::Back:
            line({ { 11, 4 }, { 3, 12 }, { 11, 20 } });
            line({ { 3, 12 }, { 21, 12 } });
            break;
        case Symbol::Search:
            circle(10, 10, 7);
            line({ { 15, 15 }, { 21, 21 } });
            break;
        case Symbol::Expand:
            line({ { 13, 4 }, { 20, 4 }, { 20, 11 } });
            line({ { 20, 4 }, { 4, 20 } });
            line({ { 4, 13 }, { 4, 20 }, { 11, 20 } });
            break;
        case Symbol::Play:
            line({ { 6, 3 }, { 20, 12 }, { 6, 21 }, { 6, 3 } });
            break;
        case Symbol::Download:
        case Symbol::Upload:
            line({ { 3, 16 }, { 3, 20 }, { 21, 20 }, { 21, 16 } });
            if (id == Symbol::Upload) {
                p->translate(0, 18);
                p->scale(1, -1);
            }
            line({ { 12, 3 }, { 12, 15 } });
            line({ { 6, 9 }, { 12, 15 }, { 18, 9 } });
            break;
        case Symbol::Recent:
            circle(12, 12, 9);
            line({ { 12, 6 }, { 12, 12 }, { 16, 14 } });
            break;
        case Symbol::Home:
            line({ { 3, 11 }, { 12, 3 }, { 21, 11 }, { 21, 21 }, { 14, 21 }, { 14, 14 }, { 10, 14 }, { 10, 21 },
                { 3, 21 }, { 3, 11 } });
            break;
        case Symbol::Trash:
            line({ { 6, 7 }, { 7, 21 }, { 17, 21 }, { 18, 7 } });
            line({ { 3, 6 }, { 21, 6 } });
            line({ { 9, 3 }, { 15, 3 } });
            break;
        case Symbol::Folder:
            line({ { 3, 5 }, { 10, 5 }, { 12, 8 }, { 21, 8 }, { 21, 20 }, { 3, 20 }, { 3, 5 } });
            break;
        case Symbol::Photo:
            box(3, 3, 18, 18);
            circle(9, 9, 2);
            line({ { 4, 19 }, { 10, 13 }, { 13, 16 }, { 17, 12 }, { 21, 16 } });
            break;
        }
        p->restore();
    }

private:
    Symbol id;
};
}

QIcon symbol(Symbol id)
{
    return QIcon(new LineIcon(id));
}

QColor accentInk(const QPalette &palette)
{
    const auto ink = palette.windowText().color();
    return mix(palette.highlight().color(), ink, palette.window().color().lightness() < 128 ? .38 : .44);
}

SettingsPair::SettingsPair(QWidget *parent)
    : QWidget(parent), groups(new QBoxLayout(QBoxLayout::TopToBottom, this))
{
    groups->setContentsMargins(0,0,0,0);
    groups->setSpacing(14);
}

QVBoxLayout *SettingsPair::addGroup(Symbol icon, const QString &title, QHBoxLayout **headingRow)
{
    auto *panel = new QFrame(this);
    panel->setObjectName(QStringLiteral("settingsGroup"));
    auto *box = new QVBoxLayout(panel);
    box->setContentsMargins(18,16,18,16);
    box->setSpacing(12);
    box->setAlignment(Qt::AlignTop);
    auto *header = new QHBoxLayout;
    if (headingRow) *headingRow = header;
    auto *marker = new QLabel(panel);
    marker->setPixmap(symbol(icon).pixmap(QSize(20,20), devicePixelRatioF(), QIcon::Selected));
    header->addWidget(marker);
    auto *label = new QLabel(title, panel);
    auto heading = font();
    heading.setBold(true);
    heading.setPointSizeF(heading.pointSizeF()+2);
    label->setFont(heading);
    label->setWordWrap(true);
    header->addWidget(label,1);
    box->addLayout(header);
    groups->addWidget(panel,1);
    return box;
}

QSize SettingsPair::minimumSizeHint() const
{
    // Let QScrollArea shrink the row before reflowing to one column.
    auto hint = QWidget::minimumSizeHint();
    int minimum = 0;
    for (int i=0; i<groups->count(); ++i)
        minimum = qMax(minimum, groups->itemAt(i)->minimumSize().width());
    hint.setWidth(minimum);
    return hint;
}

void SettingsPair::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const int pane = qMax(310, minimumSizeHint().width());
    groups->setDirection(width() >= pane*2 + groups->spacing()
        ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
}

SettingSwitch::SettingSwitch(const QString &label, QWidget *parent)
    : QCheckBox(label, parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
}

QSize SettingSwitch::sizeHint() const
{
    const int labelWidth = fontMetrics().size(Qt::TextShowMnemonic | Qt::TextSingleLine, text()).width();
    return QSize(text().isEmpty() ? 40 : labelWidth + 54, qMax(26, fontMetrics().height() + 8));
}

void SettingSwitch::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (!isEnabled())
        p.setOpacity(.52);
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const auto track = QRectF(rtl ? 3 : width() - 37, (height() - 19) / 2., 34, 19);
    const auto ink = palette().windowText().color();
    auto color = isChecked() ? palette().highlight().color() : mix(palette().window().color(), ink, .28);
    if (underMouse())
        color = mix(color, ink, .15);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(track, 9.5, 9.5);
    p.setBrush(isChecked() && color.lightness() > 175 ? QColor("#252532") : Qt::white);
    p.drawEllipse(track.center() + QPointF(isChecked() != rtl ? 7.5 : -7.5, 0), 7, 7);
    p.setPen(ink);
    // KDE inserts accelerator markers after the page is constructed.
    int flags = Qt::AlignVCenter | Qt::AlignLeading;
    flags |= Qt::TextShowMnemonic | Qt::TextSingleLine;
    if (!style()->styleHint(QStyle::SH_UnderlineShortcut, nullptr, this))
        flags |= Qt::TextHideMnemonic;
    p.drawText(rect().adjusted(rtl ? 46 : 0, 0, rtl ? 0 : -46, 0), flags, text());
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(accentInk(palette()));
        p.drawRoundedRect(track.adjusted(-2, -2, 2, 2), 12, 12);
    }
}

QString settingsStyle(const QPalette &palette)
{
    const auto window = palette.window().color();
    const auto ink = palette.windowText().color();
    const bool dark = window.lightness() < 128;
    const auto accent = palette.highlight().color();
    const auto panel = mix(window, Qt::white, dark ? .035 : .95);
    return QString::fromLatin1(R"(
        #surfaceSettings, #detailedSettings, #surfaceBody { background: %1; }
        #settingsGroup, #previewPanel, #surfaceNavigation {
            background: %2; border: 1px solid %3; border-radius: 15px;
        }
        QLabel, QCheckBox, QRadioButton, QGroupBox { color: %4; }
        QLabel[secondary="true"] { color: %5; }
        QFrame#surfaceLine { background: %3; border: none; }
        QFrame#surfaceFooter { border: none; border-top: 1px solid %3; }
        #surfaceNavigation QPushButton { text-align: left; padding: 9px 10px; }
        QLabel[eyebrow="true"] { color: %5; font-weight: bold; }
        QToolButton[disclosure="true"] { background: %2; border-radius: 10px; padding: 10px; }
        #settingsGroup QGroupBox#roundingTargets { padding: 0; margin: 0; border: 0; }
        QPushButton, QToolButton {
            color: %4; background: %9; border: 1px solid %3; border-radius: 8px;
            padding: 7px 11px;
        }
        KColorButton { min-height: 19px; padding: 5px 9px; }
        QPushButton:hover, QToolButton:hover { background: %7; border-color: %6; }
        QPushButton:focus, QToolButton:focus, QCheckBox:focus { border-color: %6; }
        QPushButton:pressed, QPushButton:checked, QToolButton:checked { background: %7; color: %6; border-color: %6; }
        QPushButton[section="true"] {
            background: transparent; border: 1px solid transparent; color: %4;
        }
        QPushButton[section="true"]:hover, QPushButton[section="true"]:focus { color: %4; background: %7; }
        QPushButton[section="true"]:checked { background: %7; color: %6; font-weight: bold; }
        QPushButton[cornerChoice="true"] { border-radius: 11px; background: %9; }
        QPushButton[cornerChoice="true"]:hover, QPushButton[cornerChoice="true"]:checked { background: %7; border-color: %6; }
        QPushButton#surfaceMore, QPushButton#matchDemo, QPushButton#lightweightWindows {
            background: %7; border-color: transparent; color: %6; font-weight: bold;
        }
        QPushButton#surfaceMore:hover, QPushButton#matchDemo:hover, QPushButton#lightweightWindows:hover,
        QPushButton#surfaceMore:focus, QPushButton#matchDemo:focus, QPushButton#lightweightWindows:focus {
            border-color: %6;
        }
        QPushButton#surfaceApply, QPushButton#setAppRule, QPushButton#loadProfile {
            background: %6; color: %1; border-color: %6; font-weight: bold;
        }
        QPushButton#surfaceApply:hover, QPushButton#setAppRule:hover, QPushButton#loadProfile:hover,
        QPushButton#surfaceApply:focus, QPushButton#setAppRule:focus, QPushButton#loadProfile:focus { border-color: %4; }
        QPushButton#surfaceDefaults, QPushButton#surfaceReset {
            color: %6; background: transparent; border-color: transparent; padding: 4px;
        }
        QPushButton#surfaceDefaults:hover, QPushButton#surfaceReset:hover,
        QPushButton#surfaceDefaults:focus, QPushButton#surfaceReset:focus { background: %7; }
        QPushButton[iconOnly="true"] { padding: 5px; border-color: transparent; background: transparent; }
        QPushButton[iconOnly="true"]:hover, QPushButton[iconOnly="true"]:focus { border-color: %6; background: %7; }
        QPushButton[iconOnly="true"]:disabled { border-color: transparent; }
        QPushButton:disabled, QPushButton#surfaceApply:disabled, QPushButton#surfaceReset:disabled,
        QPushButton#setAppRule:disabled, QPushButton#loadProfile:disabled {
            color: %8; background: transparent; border-color: %3;
        }
        QLabel#surfaceChanges { color: %4; padding: 9px 12px; background: %7; border-radius: 7px; }
        QFrame#comparison { background: %2; border-radius: 9px; }
        #comparison QPushButton { padding: 5px 10px; border-radius: 7px; background: transparent; border-color: transparent; color: %5; }
        #comparison QPushButton:checked { background: %7; color: %6; font-weight: bold; }
        #comparison QPushButton:focus, #comparison QPushButton:hover { border-color: %6; }
        #settingsNavigation { border: 1px solid %3; border-radius: 12px; outline: none; background: %2; color: %4; }
        #settingsNavigation::item { padding-left: 10px; border: 1px solid transparent; border-radius: 9px; }
        #settingsNavigation::item:hover { background: %9; color: %4; }
        #settingsNavigation::item:selected { background: %7; color: %6; }
        #settingsNavigation::item:focus { border-color: %6; }
        QScrollArea, QScrollArea > QWidget > QWidget, QTabWidget::pane { background: transparent; border: none; }
        QScrollBar:vertical { width: 8px; margin: 2px 0; background: transparent; }
        QScrollBar::handle:vertical { background: %3; min-height: 28px; border-radius: 4px; }
        QScrollBar::handle:vertical:hover { background: %5; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
        QSlider { background: transparent; min-height: 22px; }
        QSlider::groove:horizontal { height: 5px; border-radius: 2px; background: %3; }
        QSlider::sub-page:horizontal { background: %6; border-radius: 2px; }
        QSlider::handle:horizontal { background: %6; width: 16px; margin: -6px 0; border-radius: 8px; }
        QSlider::handle:horizontal:focus { border: 2px solid %4; }
        QSlider::handle:horizontal:disabled, QSlider::sub-page:horizontal:disabled { background: %8; }
        QCheckBox, QRadioButton { spacing: 8px; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QListWidget#easyExcludedApps {
            background: %9; border: 1px solid %3; border-radius: 7px; color: %4;
            padding: 5px 9px; min-height: 19px; selection-background-color: %7; selection-color: %4;
        }
        QComboBox::drop-down { border: none; width: 24px; }
        QSpinBox::up-button, QDoubleSpinBox::up-button,
        QSpinBox::down-button, QDoubleSpinBox::down-button { border: none; width: 20px; }
        QComboBox::down-arrow { image: url(:/rounded/settings/down.svg); width: 11px; height: 7px; }
        QSpinBox::up-arrow, QDoubleSpinBox::up-arrow { image: url(:/rounded/settings/up.svg); width: 9px; height: 6px; }
        QSpinBox::down-arrow, QDoubleSpinBox::down-arrow { image: url(:/rounded/settings/down.svg); width: 9px; height: 6px; }
        QComboBox QLineEdit, QAbstractSpinBox QLineEdit { background: transparent; padding: 0; min-height: 0; border: none; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border-color: %6; }
        QLineEdit:disabled, QComboBox:disabled, QAbstractSpinBox:disabled, QCheckBox:disabled { color: %8; }
        QGroupBox { border: none; border-radius: 10px; margin-top: 10px; padding: 14px 6px 6px; }
        QGroupBox QGroupBox { background: %9; border: 1px solid %3; }
        QTableWidget, QListWidget#InclusionList, QListWidget#ExclusionList { background: %9; border: 1px solid %3; border-radius: 8px; }
        QHeaderView::section { background: %9; color: %5; padding: 5px; border: none; }
        QToolButton[disclosure="true"]:hover, QToolButton[disclosure="true"]:focus { border-color: %6; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 5px; }
    )")
        .arg(mix(window, dark ? QColor("#080914") : QColor("#eef3fb"), dark ? .42 : .62).name(), panel.name(), mix(panel, ink, .13).name(), ink.name(),
            mix(panel, ink, .74).name(), accentInk(palette).name(), mix(panel, accent, dark ? .21 : .12).name(),
            mix(panel, ink, .48).name(), mix(panel, ink, dark ? .04 : .028).name());
}
}
