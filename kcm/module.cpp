#include <KQuickConfigModule>
#include <KPluginFactory>
#include <QProcess>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

class RoundedModule : public KQuickConfigModule
{
    Q_OBJECT
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    RoundedModule(QObject *parent, const KPluginMetaData &data)
        : KQuickConfigModule(parent, data)
    {
        connect(&process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            if (checking) {
                checking = false;
                setMessage(QString::fromUtf8(code == 0 ? process.readAllStandardOutput()
                                                       : process.readAllStandardError()).trimmed());
                Q_EMIT busyChanged();
                return;
            }
            if (code == 0 && status == QProcess::NormalExit && effectPending) {
                effectPending = false;
                process.start(QStringLiteral("python3"), {QStringLiteral(SETUP_ROOT) + QStringLiteral("/scripts/effect-controls.py"),
                    QStringLiteral("apply"), QString::fromUtf8(QJsonDocument::fromVariant(effectValues).toJson(QJsonDocument::Compact))});
                Q_EMIT busyChanged();
                return;
            }
            if (code == 0 && status == QProcess::NormalExit && syncPending) {
                syncPending = false;
                process.start(QStringLiteral("python3"), {QStringLiteral(SETUP_ROOT) + QStringLiteral("/scripts/sync-service.py"),
                    syncEnabled ? QStringLiteral("enable") : QStringLiteral("disable")});
                Q_EMIT busyChanged();
                return;
            }
            syncPending = false;
            effectPending = false;
            setMessage(code == 0 && status == QProcess::NormalExit
                ? QStringLiteral("Settings applied.")
                : QString::fromUtf8(process.readAllStandardError()).trimmed());
            if (m_message.isEmpty()) setMessage(QStringLiteral("Operation failed."));
            Q_EMIT busyChanged();
        });
        connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
            setMessage(process.errorString());
            Q_EMIT busyChanged();
        });
    }
    QString message() const { return m_message; }
    bool busy() const { return process.state() != QProcess::NotRunning; }
    Q_INVOKABLE QVariantMap savedPreset() const
    {
        const QString dir = qEnvironmentVariable("XDG_STATE_HOME",
            QDir::homePath() + QStringLiteral("/.local/state"));
        QFile file(dir + QStringLiteral("/kde-rounded-setup/preset.json"));
        if (!file.open(QIODevice::ReadOnly)) return {};
        return QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
    }
    Q_INVOKABLE QVariantMap effectSettings() const
    {
        QProcess reader;
        reader.start(QStringLiteral("python3"), {QStringLiteral(SETUP_ROOT) + QStringLiteral("/scripts/effect-controls.py"), QStringLiteral("read")});
        if (!reader.waitForFinished(5000)) return {};
        return QJsonDocument::fromJson(reader.readAllStandardOutput()).object().toVariantMap();
    }
    Q_INVOKABLE QVariantList effectFields() const
    {
        QProcess reader;
        reader.start(QStringLiteral("python3"), {QStringLiteral(SETUP_ROOT) + QStringLiteral("/scripts/effect-controls.py"), QStringLiteral("fields")});
        if (!reader.waitForFinished(5000)) return {};
        return QJsonDocument::fromJson(reader.readAllStandardOutput()).array().toVariantList();
    }
    Q_INVOKABLE bool effectEnabled() const
    {
        QProcess reader;
        reader.start(QStringLiteral("kreadconfig6"), {QStringLiteral("--file"), QStringLiteral("kwinrc"),
            QStringLiteral("--group"), QStringLiteral("Plugins"), QStringLiteral("--key"),
            QStringLiteral("kwin4_effect_shapecornersEnabled"), QStringLiteral("--default"), QStringLiteral("auto")});
        if (!reader.waitForFinished(3000)) return false;
        const auto enabled = reader.readAllStandardOutput().trimmed();
        if (enabled != "auto") return enabled == "true";
        reader.start(QStringLiteral("qdbus6"), {QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
                     QStringLiteral("org.kde.kwin.Effects.loadedEffects")});
        return reader.waitForFinished(3000) && reader.readAllStandardOutput().contains("kwin4_effect_shapecorners");
    }
    Q_INVOKABLE bool subtleMotion() const
    {
        QProcess reader;
        reader.start(QStringLiteral("kreadconfig6"), {QStringLiteral("--file"), QStringLiteral("kdeglobals"),
            QStringLiteral("--group"), QStringLiteral("KDE"), QStringLiteral("--key"),
            QStringLiteral("AnimationDurationFactor"), QStringLiteral("--default"), QStringLiteral("1")});
        return reader.waitForFinished(3000) && reader.readAllStandardOutput().trimmed().toDouble() == 0.75;
    }
    Q_INVOKABLE void apply(const QString &radius, const QString &accent, bool motion, bool effect, bool sync, const QVariantMap &advanced)
    {
        if (busy()) return;
        QStringList args{QStringLiteral("--radius"), radius, QStringLiteral("--accent"), accent};
        if (motion) args << QStringLiteral("--minimal-motion");
        else if (subtleMotion()) args << QStringLiteral("--normal-motion");

        syncPending = true;
        syncEnabled = sync;
        effectPending = effect;
        effectValues = advanced;
        start(QStringLiteral("/install.sh"), args);
    }
    Q_INVOKABLE QVariantMap profiles() const
    {
        QFile file(stateFile(QStringLiteral("profiles.json")));
        if (!file.open(QIODevice::ReadOnly)) return {};
        return QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
    }
    Q_INVOKABLE bool syncActive() const
    {
        const QString config = qEnvironmentVariable("XDG_CONFIG_HOME", QDir::homePath() + QStringLiteral("/.config"));
        return QFileInfo::exists(config + QStringLiteral("/systemd/user/default.target.wants/kde-rounded-colors.path"));
    }
    Q_INVOKABLE void saveProfile(const QString &name, const QVariantMap &values)
    {
        if (name.trimmed().isEmpty()) return;
        auto all = profiles();
        all.insert(name.trimmed(), values);
        const QString path = stateFile(QStringLiteral("profiles.json"));
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(QJsonDocument::fromVariant(all).toJson());
            file.commit();
            Q_EMIT profilesChanged();
        }
    }
    Q_INVOKABLE void deleteProfile(const QString &name)
    {
        if (name.trimmed().isEmpty()) return;
        auto all = profiles();
        if (!all.remove(name.trimmed())) return;
        const QString path = stateFile(QStringLiteral("profiles.json"));
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(QJsonDocument::fromVariant(all).toJson());
            file.commit();
            Q_EMIT profilesChanged();
        }
    }
    Q_INVOKABLE void restore()
    {
        if (!busy()) start(QStringLiteral("/uninstall.sh"), {});
    }
    Q_INVOKABLE void check()
    {
        if (busy()) return;
        checking = true;
        setMessage(QStringLiteral("Checking theme…"));
        process.start(QStringLiteral("python3"),
            {QStringLiteral(SETUP_ROOT) + QStringLiteral("/scripts/check-theme.py")});
        Q_EMIT busyChanged();
    }
Q_SIGNALS:
    void messageChanged();
    void busyChanged();
    void profilesChanged();
private:
    QString stateFile(const QString &name) const
    {
        return qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + QStringLiteral("/.local/state"))
            + QStringLiteral("/kde-rounded-setup/") + name;
    }
    void setMessage(const QString &value) { m_message = value; Q_EMIT messageChanged(); }
    void start(const QString &script, const QStringList &args)
    {
        setMessage(QStringLiteral("Working…"));
        process.start(QStringLiteral(SETUP_ROOT) + script, args);
        Q_EMIT busyChanged();
    }
    QProcess process;
    QString m_message;
    bool syncPending = false;
    bool effectPending = false;
    QVariantMap effectValues;
    bool syncEnabled = false;
    bool checking = false;
};

K_PLUGIN_CLASS_WITH_JSON(RoundedModule, "kcm_kde_rounded_setup.json")
#include "module.moc"
