#pragma once

#include <QFileInfo>
#include <QStandardPaths>
#include <QString>

namespace ShapeCorners
{
inline QString setupRoot()
{
    const auto folder = QStringLiteral("kde-rounded-setup/runtime");
    const auto installed = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                   folder + QStringLiteral("/install.sh"));
    if (!installed.isEmpty())
        return QFileInfo(installed).absolutePath();
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1Char('/') + folder;
}
}
