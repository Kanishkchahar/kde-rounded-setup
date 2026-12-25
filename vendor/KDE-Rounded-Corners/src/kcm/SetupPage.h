#pragma once

#include <QJsonObject>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QProcess;
class QSlider;
namespace Ui
{
class Form;
}

namespace ShapeCorners
{
class SetupPage final : public QWidget
{
    Q_OBJECT
  public:
    explicit SetupPage(Ui::Form &form);
    void reload();
    void resetDefaults();
    bool apply();
    bool changed() const;
    bool atDefaults() const;

  Q_SIGNALS:
    void edited();
    void restored();

  private:
    Ui::Form &ui;
    QComboBox *radius, *accent, *profiles;
    QCheckBox *glass, *motion, *sync, *before;
    QLabel *preview, *status;
    QSlider *transparency;
    QJsonObject baseline, baselineWindows, schema, savedProfiles;
    bool updating = false;
    QJsonObject popupValues() const;
    QJsonObject windowValues() const;
    void setPopup(const QJsonObject &values);
    void selectLook(const QJsonObject &values);
    void updatePreview();
    void updateProfiles(const QString &selected = {});
    void saveProfile(bool remove);
    bool run(const QString &program, const QStringList &arguments, QByteArray *output = nullptr);
    QJsonObject readJson(const QString &script, const QStringList &arguments = {});
};
} // namespace ShapeCorners
