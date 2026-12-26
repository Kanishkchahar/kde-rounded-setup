#include "BreezeConfig.h"

#include <KConfig>
#include <KConfigGroup>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <iostream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir directory;
    if (!directory.isValid()) {
        return 1;
    }
    const auto file = directory.filePath(QStringLiteral("breezerc"));
    {
        KConfig config(file, KConfig::SimpleConfig);
        auto settings = config.group(QStringLiteral("Common"));
        settings.writeEntry("OutlineIntensity", "OutlineHigh");
        settings.writeEntry("OutlineEnabled", false);
        settings.writeEntry("Unrelated", true);
        if (!ShapeCorners::updateBreezeConfig(config, true)
            || settings.readEntry("OutlineIntensity", "") != QStringLiteral("OutlineOff")
            || settings.readEntry("RoundedCorners", true)
            || ShapeCorners::updateBreezeConfig(config, true)) {
            return 2;
        }
    }
    {
        KConfig config(file, KConfig::SimpleConfig);
        auto settings = config.group(QStringLiteral("Common"));
        // Simulate editing a preference before the effect unloads.
        settings.writeEntry("OutlineEnabled", true);
        if (!ShapeCorners::updateBreezeConfig(config, false)
            || settings.readEntry("OutlineIntensity", "") != QStringLiteral("OutlineHigh")
            || settings.hasKey("RoundedCorners")
            || !settings.readEntry("OutlineEnabled", false)
            || !settings.readEntry("Unrelated", false)
            || config.hasGroup(QStringLiteral("ShapeCornersBreezeBackup"))) {
            return 3;
        }
        if (!ShapeCorners::updateBreezeConfig(config, true)) {
            return 4;
        }
        settings.writeEntry("OutlineIntensity", "OutlineLow");
        if (!ShapeCorners::updateBreezeConfig(config, false)
            || settings.readEntry("OutlineIntensity", "") != QStringLiteral("OutlineLow")
            || !settings.readEntry("OutlineEnabled", false)) {
            return 5;
        }
    }
    std::cout << "Breeze preferences, unset entries, and edits during the effect were restored correctly.\n";
}
