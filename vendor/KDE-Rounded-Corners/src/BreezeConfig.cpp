#include "BreezeConfig.h"

#include <KConfig>
#include <KConfigGroup>
#include <QDebug>
#include <kconfig_version.h>
#include <utility>

bool ShapeCorners::updateBreezeConfig(KConfig &config, bool suppress)
{
    auto decoration = config.group(QStringLiteral("Common"));
    auto backup = config.group(QStringLiteral("ShapeCornersBreezeBackup"));
    bool changed = false;
    for (const auto &[key, overrideValue] : {std::pair{"OutlineIntensity", "OutlineOff"},
                                            std::pair{"RoundedCorners", "false"},
                                            std::pair{"OutlineEnabled", "false"}}) {
        const auto value = QString::fromLatin1(overrideValue);
        const auto current = decoration.readEntry(key, QString());
        const auto missingKey = QString::fromLatin1(key) + QStringLiteral("WasUnset");
        if (decoration.isEntryImmutable(key)) {
            continue;
        }
        if (suppress) {
            if (current == value) {
                continue;
            }
            const bool missing = !decoration.hasKey(key);
            backup.writeEntry(missingKey, missing);
            if (!missing) {
                backup.writeEntry(key, current);
            }
            decoration.writeEntry(key, value);
            changed = true;
        } else if (backup.hasKey(missingKey)) {
            // Leave alone a preference the user changed while the effect was active.
            if (current == value) {
                if (backup.readEntry(missingKey, false)) {
                    decoration.deleteEntry(key);
                } else {
                    decoration.writeEntry(key, backup.readEntry(key, QString()));
                }
                changed = true;
            }
            backup.deleteEntry(missingKey);
            backup.deleteEntry(key);
        }
    }
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    const bool saved = config.syncNow();
#else
    const bool saved = config.sync();
#endif
    if (!saved) {
        qWarning() << "ShapeCorners: could not save Breeze decoration settings.";
        return false;
    }
    return changed;
}
