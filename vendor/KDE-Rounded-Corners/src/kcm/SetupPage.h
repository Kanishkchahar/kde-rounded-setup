#pragma once

#include <QJsonObject>
#include <QWidget>
#include "EditHistory.h"

class QBoxLayout;
class QCheckBox;
class QComboBox;
class QLabel;
class QProcess;
class QSlider;
class QLineEdit;
class QPushButton;
class QTimer;
namespace Ui
{
class Form;
}

namespace ShapeCorners
{
class Preview;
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
    QWidget *previewWidget() const { return previewPanel; }
    QWidget *previewScene() const;
    void watchControls();
    QJsonObject currentWindows() const { return windowValues(); }

  Q_SIGNALS:
    void edited();
    void restored();
    void previewOptionsChanged(bool expanded);

  private:
    void resizeEvent(QResizeEvent *event) override;
    QBoxLayout *looks;
    Ui::Form &ui;
    QComboBox *radius, *tooltipRadius, *accent, *profiles;
    QComboBox *previewState = nullptr;
    QCheckBox *glass, *motion, *sync, *before, *blur, *windowBlur;
    QLabel *status, *summary;
    Preview *preview;
    QWidget *previewPanel;
    QComboBox *windowState, *sampleType, *previewZoom;
    QLineEdit *sampleApp;
    QPushButton *review;
    QTimer *refreshTimer;
    EditHistory history;
    QTimer *remember;
    QPushButton *undo, *redo;
    void rememberEdit();
    void expandedPreview();
    void scheduleLooks();
    void reviewChanges();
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
