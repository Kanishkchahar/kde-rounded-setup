#pragma once
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

namespace ShapeCorners {
struct AppRule {
    int radius = -1;
    int width = -1;

    // Match whole WM_CLASS tokens (XWayland instance/class or Wayland app ID).
    // Never treat a document title or a substring as an application identity.
    static AppRule forClass(const QString &encoded, const QString &identity)
    {
        if (encoded.isEmpty()) return {};
        const auto rules = QJsonDocument::fromJson(encoded.toUtf8()).object();
        for (const auto &token : identity.toLower().split(QChar::Space, Qt::SkipEmptyParts)) {
            const auto rule = rules.value(token).toObject();
            if (!rule.isEmpty())
                return {qBound(-1, rule.value(QStringLiteral("radius")).toInt(-1), 100),
                        qBound(-1, rule.value(QStringLiteral("width")).toInt(-1), 20)};
        }
        return {};
    }
};
}
