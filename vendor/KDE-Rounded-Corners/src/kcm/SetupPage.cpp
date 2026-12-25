#include "SetupPage.h"
#include "ui_KCM.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QColorDialog>
#include <QDir>
#include <QFileInfo>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QSaveFile>
#include <QSlider>
#include <QScopedValueRollback>

using namespace ShapeCorners;
using namespace Qt::StringLiterals;

namespace
{
const QString root = QStringLiteral(ROUNDED_SETUP_ROOT);
const QString state =
    qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + u"/.local/state"_s) + u"/kde-rounded-setup/"_s;
const QString profilesFile = state + u"profiles.json"_s;
const QStringList sizes{u"small"_s, u"medium"_s, u"large"_s};
const QStringList accents{u"system"_s, u"lavender"_s, u"blue"_s, u"neutral"_s};
const QJsonObject defaults{{u"radius"_s, sizes[1]},
                           {u"accent"_s, accents[0]},
                           {u"glass"_s, false},
                           {u"transparency"_s, 16},
                           {u"motion"_s, false},
                           {u"sync"_s, false}};

QString listText(QListWidget *list)
{
    QStringList result;
    for (int i = 0; i < list->count(); ++i)
        result << list->item(i)->text();
    return result.join(u',');
}

// Use the original effect widgets as the single source of window settings.
const char *propertyFor(QWidget *control)
{
    if (qobject_cast<QComboBox *>(control))
        return "currentIndex";
    if (qobject_cast<KColorButton *>(control))
        return "color";
    if (qobject_cast<QAbstractButton *>(control))
        return "checked";
    return "value";
}
} // namespace

SetupPage::SetupPage(Ui::Form &form) : QWidget(form.tabWidget), ui(form)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(10);
    auto *looks = new QHBoxLayout;
    layout->addLayout(looks);
    preview = new QLabel(this);
    preview->setAlignment(Qt::AlignCenter);
    preview->setFixedHeight(112);
    layout->addWidget(preview);
    before = new QCheckBox(i18n("Show saved appearance"), this);
    layout->addWidget(before);
    auto *fields = new QFormLayout;
    layout->addLayout(fields);
    radius = new QComboBox(this);
    radius->setObjectName(u"popupRadius"_s);
    radius->addItems({i18n("Small (12 px)"), i18n("Medium (18 px)"), i18n("Large (24 px)")});
    auto *sizeRow = new QHBoxLayout;
    sizeRow->addWidget(radius, 1);
    auto *match = new QPushButton(i18n("Match window corners"), this);
    sizeRow->addWidget(match);
    fields->addRow(i18n("Popup corners"), sizeRow);
    auto *colors = new QHBoxLayout;
    accent = new QComboBox(this);
    accent->addItems(accents);
    colors->addWidget(accent, 1);
    auto *pick = new QPushButton(i18n("Choose color…"), this);
    colors->addWidget(pick);
    fields->addRow(i18n("Accent"), colors);
    glass = new QCheckBox(i18n("Glass popups and tooltips"), this);
    glass->setObjectName(u"glassPopups"_s);
    transparency = new QSlider(Qt::Horizontal, this);
    transparency->setObjectName(u"popupTransparency"_s);
    transparency->setRange(0, 100);
    transparency->setValue(16);
    transparency->setEnabled(false);
    transparency->setToolTip(i18n("0% = solid background; 100% = transparent background. Text stays visible."));
    auto *amount = new QLabel(i18n("%1%", 16), this);
    auto *transparencyRow = new QHBoxLayout;
    transparencyRow->addWidget(transparency, 1);
    transparencyRow->addWidget(amount);
    fields->addRow(i18n("Popup transparency"), transparencyRow);
    connect(transparency, &QSlider::valueChanged, this, [amount](int value) { amount->setText(i18n("%1%", value)); });
    connect(glass, &QCheckBox::toggled, transparency, &QSlider::setEnabled);
    motion = new QCheckBox(i18n("Shorten desktop animations"), this);
    sync = new QCheckBox(i18n("Sync KDE colors and check compatibility after updates"), this);
    auto *popups = new QCheckBox(i18n("Round menus, tooltips and notifications (bundled effect)"), this);
    popups->setObjectName(u"kcfg_IncludePopups"_s);
    for (auto *box : {glass, motion, sync, popups})
        layout->addWidget(box);
    auto *row = new QHBoxLayout;
    profiles = new QComboBox(this);
    profiles->setPlaceholderText(i18n("Saved profiles"));
    row->addWidget(profiles, 1);
    auto *load = new QPushButton(i18n("Load"), this);
    auto *save = new QPushButton(i18n("Save as…"), this);
    auto *remove = new QPushButton(i18n("Delete"), this);
    for (auto *button : {load, save, remove})
        row->addWidget(button);
    layout->addLayout(row);
    auto *actions = new QHBoxLayout;
    auto *check = new QPushButton(i18n("Check compatibility"), this);
    auto *restore = new QPushButton(i18n("Restore previous setup…"), this);
    actions->addWidget(check);
    actions->addWidget(restore);
    layout->addLayout(actions);
    status = new QLabel(this);
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    layout->addWidget(status);
    profiles->setObjectName(u"setupProfiles"_s);
    load->setObjectName(u"loadProfile"_s);
    auto available = [this, load, remove] {
        load->setEnabled(profiles->currentIndex() >= 0);
        remove->setEnabled(profiles->currentIndex() >= 0);
    };
    connect(profiles, &QComboBox::currentIndexChanged, this, available);
    available();
    layout->addStretch();

    schema = readJson(u"effect-controls.py"_s, {u"schema"_s});
    const auto presets = readJson(u"looks.py"_s);
    for (const auto &name : {u"Minimal"_s, u"Glass"_s, u"Soft"_s, u"Extra Rounded"_s}) {
        auto *button = new QPushButton(name, this);
        button->setObjectName(name);
        button->setEnabled(presets.contains(name));
        looks->addWidget(button);
        connect(button, &QPushButton::clicked, this,
                [this, values = presets.value(name).toObject()] { selectLook(values); });
    }
    connect(match, &QPushButton::clicked, this, [this] {
        const int px = (radius->currentIndex() + 2) * 6;
        ui.kcfg_Size->setValue(px);
        ui.kcfg_InactiveCornerRadius->setValue(px);
    });
    connect(pick, &QPushButton::clicked, this, [this] {
        const auto color = QColorDialog::getColor(palette().highlight().color(), this);
        if (!color.isValid())
            return;
        if (accent->findText(color.name()) < 0)
            accent->addItem(color.name());
        accent->setCurrentText(color.name());
    });
    connect(check, &QPushButton::clicked, this, [this] {
        QByteArray output;
        if (run(root + u"/install.sh"_s, {u"--check"_s}, &output))
            QMessageBox::information(this, i18n("Compatibility"), QString::fromUtf8(output));
    });
    connect(restore, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, i18n("Restore previous setup"),
                                  i18n("Restore the original desktop appearance and discard pending edits?")) !=
            QMessageBox::Yes)
            return;
        if (run(root + u"/uninstall.sh"_s, {})) {
            Q_EMIT restored();
            status->setText(i18n("Previous setup restored."));
        }
    });
    connect(save, &QPushButton::clicked, this, [this] { saveProfile(false); });
    connect(remove, &QPushButton::clicked, this, [this] { saveProfile(true); });
    connect(load, &QPushButton::clicked, this, [this] {
        if (profiles->currentIndex() >= 0)
            selectLook(savedProfiles.value(profiles->currentText()).toObject());
    });
    connect(before, &QCheckBox::toggled, this, &SetupPage::updatePreview);
    connect(ui.kcfg_Size, &QDoubleSpinBox::valueChanged, this, &SetupPage::updatePreview);
    connect(ui.kcfg_InactiveCornerRadius, &QDoubleSpinBox::valueChanged, this, &SetupPage::updatePreview);
    auto change = [this] {
        if (updating)
            return;
        before->setChecked(false);
        updatePreview();
        Q_EMIT edited();
    };
    connect(transparency, &QSlider::valueChanged, this, change);
    for (auto *box : {glass, motion, sync})
        connect(box, &QCheckBox::toggled, this, change);
    for (auto *box : {radius, accent})
        connect(box, &QComboBox::currentIndexChanged, this, change);
}

bool SetupPage::run(const QString &program, const QStringList &args, QByteArray *output)
{
    QProcess process;
    process.start(program, args);
    if (!process.waitForStarted(3000) || !process.waitForFinished(30000) ||
        process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const auto error = QString::fromUtf8(process.readAllStandardError()).trimmed();
        status->setText(error.isEmpty() ? process.errorString() : error);
        ui.tabWidget->setCurrentWidget(this);
        return false;
    }
    if (output)
        *output = process.readAllStandardOutput();
    return true;
}

QJsonObject SetupPage::readJson(const QString &script, const QStringList &args)
{
    QByteArray data;
    if (!run(u"python3"_s, QStringList{root + u"/scripts/"_s + script} + args, &data))
        return {};
    return QJsonDocument::fromJson(data).object();
}

QJsonObject SetupPage::popupValues() const
{
    return {{u"radius"_s, sizes.value(radius->currentIndex())},
            {u"accent"_s, accent->currentText()},
            {u"glass"_s, glass->isChecked()},
            {u"transparency"_s, transparency->value()},
            {u"motion"_s, motion->isChecked()},
            {u"sync"_s, sync->isChecked()}};
}

QJsonObject SetupPage::windowValues() const
{
    QJsonObject result;
    for (auto it = schema.begin(); it != schema.end(); ++it) {
        auto *field = ui.tabWidget->parentWidget()->findChild<QWidget *>(u"kcfg_"_s + it.value().toString());
        if (!field)
            continue;
        QVariant value = field->property(propertyFor(field));
        if (value.metaType().id() == QMetaType::QColor)
            value = value.value<QColor>().name();
        result.insert(it.key(), QJsonValue::fromVariant(value));
    }
    result.insert(u"inclusions"_s, listText(ui.InclusionList));
    result.insert(u"exclusions"_s, listText(ui.ExclusionList));
    return result;
}

void SetupPage::setPopup(const QJsonObject &v)
{
    QScopedValueRollback guard(updating, true);
    before->setChecked(false);
    radius->setCurrentIndex(sizes.indexOf(v.value(u"radius"_s).toString()));
    const auto color = v.value(u"accent"_s).toString();
    if (accent->findText(color) < 0)
        accent->addItem(color);
    accent->setCurrentText(color);
    glass->setChecked(v.value(u"glass"_s).toBool());
    transparency->setValue(v.value(u"transparency"_s).toInt(16));
    if (v.contains(u"motion"_s))
        motion->setChecked(v.value(u"motion"_s).toBool());
    if (v.contains(u"sync"_s))
        sync->setChecked(v.value(u"sync"_s).toBool());
    updatePreview();
}

void SetupPage::reload()
{
    updateProfiles(profiles->currentText());
    baseline = defaults;
    const auto saved = readJson(u"looks.py"_s, {state + u"preset.json"_s});
    if (!saved.isEmpty()) {
        baseline[u"radius"_s] = saved.value(u"radius"_s);
        baseline[u"accent"_s] = saved.value(u"accent"_s);
        baseline[u"glass"_s] = saved.value(u"finish"_s) == u"glass"_s;
        baseline[u"transparency"_s] = saved.value(u"transparency"_s).toInt(16);
    }
    const auto global = KSharedConfig::openConfig(u"kdeglobals"_s);
    global->reparseConfiguration();
    baseline[u"motion"_s] = global->group(u"KDE"_s).readEntry("AnimationDurationFactor", 1.0) == 0.75;
    baseline[u"sync"_s] =
        QFileInfo::exists(qEnvironmentVariable("XDG_CONFIG_HOME", QDir::homePath() + u"/.config"_s) +
                          u"/systemd/user/default.target.wants/kde-rounded-colors.path"_s);
    baselineWindows = windowValues();
    setPopup(baseline);
}

bool SetupPage::changed() const
{
    return popupValues() != baseline ||
           listText(ui.InclusionList) != baselineWindows.value(u"inclusions"_s).toString() ||
           listText(ui.ExclusionList) != baselineWindows.value(u"exclusions"_s).toString();
}
bool SetupPage::atDefaults() const { return popupValues() == defaults; }

void SetupPage::resetDefaults()
{
    setPopup(defaults);
    Q_EMIT edited();
}

bool SetupPage::apply()
{
    const auto current = popupValues();
    // Window-only edits should still work without installing a Plasma theme.
    if (current == baseline && !QFileInfo::exists(state + u"settings.json"_s))
        return true;
    if (current != baseline) {
        QStringList args{u"--radius"_s, sizes.value(radius->currentIndex()), u"--accent"_s, accent->currentText()};
        if (glass->isChecked())
            args << u"--transparency"_s << QString::number(transparency->value());
        if (motion->isChecked() != baseline.value(u"motion"_s).toBool())
            args << (motion->isChecked() ? u"--minimal-motion"_s : u"--normal-motion"_s);
        if (!run(root + u"/install.sh"_s, args))
            return false;
    }
    if (sync->isChecked() != baseline.value(u"sync"_s).toBool() &&
        !run(u"python3"_s, {root + u"/scripts/sync-service.py"_s, sync->isChecked() ? u"enable"_s : u"disable"_s}))
        return false;
    const auto now = windowValues();
    QJsonArray keys;
    for (auto it = now.begin(); it != now.end(); ++it)
        if (it.value() != baselineWindows.value(it.key()))
            keys.append(schema.value(it.key()));
    if (!keys.isEmpty() &&
        !run(u"python3"_s, {root + u"/scripts/state.py"_s, u"save"_s, u"native"_s,
                            QString::fromUtf8(QJsonDocument(keys).toJson(QJsonDocument::Compact))}))
        return false;
    status->clear();
    return true;
}

void SetupPage::selectLook(const QJsonObject &values)
{
    const auto advanced = values.value(u"advanced"_s).toObject();
    if (!advanced.isEmpty() &&
        !run(u"python3"_s, {root + u"/scripts/effect-controls.py"_s, u"validate"_s,
                            QString::fromUtf8(QJsonDocument(advanced).toJson(QJsonDocument::Compact))}))
        return;
    setPopup(values);
    const QSignalBlocker animation(ui.AnimationCheckbox), primary(ui.primaryOutline), second(ui.secondaryOutline),
        outer(ui.outerOutline);
    for (auto it = advanced.begin(); it != advanced.end(); ++it) {
        auto *field =
            ui.tabWidget->parentWidget()->findChild<QWidget *>(u"kcfg_"_s + schema.value(it.key()).toString());
        if (!field)
            continue;
        QVariant value = it.value().toVariant();
        if (qobject_cast<KColorButton *>(field))
            value = QColor(value.toString());
        field->setProperty(propertyFor(field), value);
    }
    for (const auto &key : {u"inclusions"_s, u"exclusions"_s}) {
        if (!advanced.contains(key))
            continue;
        auto *list = key == u"inclusions"_s ? ui.InclusionList : ui.ExclusionList;
        list->clear();
        list->addItems(advanced.value(key).toString().split(u',', Qt::SkipEmptyParts));
    }
    ui.AnimationCheckbox->setChecked(ui.kcfg_AnimationDuration->value() > 0);
    ui.kcfg_AnimationDuration->setEnabled(ui.AnimationCheckbox->isChecked());
    ui.primaryOutline->setChecked(ui.kcfg_OutlineThickness->value() > 0 ||
                                  ui.kcfg_InactiveOutlineThickness->value() > 0);
    ui.secondaryOutline->setChecked(ui.kcfg_SecondOutlineThickness->value() > 0 ||
                                    ui.kcfg_InactiveSecondOutlineThickness->value() > 0);
    ui.outerOutline->setChecked(ui.kcfg_OuterOutlineThickness->value() > 0 ||
                                ui.kcfg_InactiveOuterOutlineThickness->value() > 0);
    updatePreview();
    Q_EMIT edited();
}

void SetupPage::updateProfiles(const QString &selected)
{
    savedProfiles = readJson(u"looks.py"_s, {profilesFile});
    profiles->clear();
    profiles->addItems(savedProfiles.keys());
    profiles->setCurrentIndex(qMax(0, profiles->findText(selected)));
}

void SetupPage::saveProfile(bool remove)
{
    auto name = profiles->currentText();
    if (!remove)
        name = QInputDialog::getText(this, i18n("Save profile"), i18n("Name")).trimmed();
    if (name.isEmpty())
        return;
    updateProfiles(name);
    if (savedProfiles.contains(name) &&
        QMessageBox::question(this, i18n("Profiles"),
                              remove ? i18n("Delete %1?", name) : i18n("Replace %1?", name)) != QMessageBox::Yes)
        return;
    auto next = savedProfiles;
    if (remove)
        next.remove(name);
    else {
        auto values = popupValues();
        values.insert(u"advanced"_s, windowValues());
        values.insert(u"effect"_s, true);
        next.insert(name, values);
    }
    QDir().mkpath(state);
    QSaveFile file(profilesFile);
    const auto data = QJsonDocument(next).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        status->setText(file.errorString());
        return;
    }
    updateProfiles(name);
}

void SetupPage::updatePreview()
{
    const bool saved = before->isChecked();
    const auto values = saved ? baseline : popupValues();
    const auto name = values.value(u"accent"_s).toString();
    const int index = accents.indexOf(name);
    const QList<QColor> colors{palette().highlight().color(), QColor(196, 167, 231), QColor(100, 160, 235),
                               QColor(150, 150, 150)};
    const auto tint = index < 0 ? QColor(name) : colors[index];
    const int px = (sizes.indexOf(values.value(u"radius"_s).toString()) + 2) * 6;
    const int win = saved ? baselineWindows.value(u"activeRadius"_s).toInt() : qRound(ui.kcfg_Size->value());
    const qreal scale = devicePixelRatioF();
    QPixmap pix(qRound(440 * scale), qRound(110 * scale));
    pix.setDevicePixelRatio(scale);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QColor backdrop(tint);
    backdrop.setAlpha(42);
    p.setBrush(backdrop);
    p.drawRoundedRect(QRectF(0, 0, 440, 110), 22, 22);
    for (int i = 0; i < 2; ++i) {
        const int x = 16 + i * 210;
        const int r = i ? px : win;
        auto fill = palette().base().color();
        if (i && values.value(u"glass"_s).toBool())
            fill.setAlphaF((100 - values.value(u"transparency"_s).toInt(16)) / 100.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 22));
        p.drawRoundedRect(QRectF(x, 19, 198, 78), r, r);
        p.setBrush(fill);
        p.drawRoundedRect(QRectF(x, 15, 198, 78), r, r);
        p.setPen(palette().text().color());
        p.drawText(QRect(x + 16, 23, 166, 30), Qt::AlignVCenter,
                   i ? i18n("Popup · %1 px", r) : i18n("Window · %1 px", r));
        p.setPen(Qt::NoPen);
        p.setBrush(backdrop);
        p.drawRoundedRect(QRectF(x + 16, 62, 166, 8), 4, 4);
        p.setBrush(tint);
        p.drawRoundedRect(QRectF(x + 16, 62, i ? 115 : 78, 8), 4, 4);
    }
    p.end();
    preview->setPixmap(pix);
}
