#pragma once
#include <QWidget>
#include "EditHistory.h"
#include <QJsonObject>
#include <array>
#include <QPointer>
class QButtonGroup;
class QBoxLayout;
class QComboBox;
class QShortcut;
class QScrollArea;
class QCheckBox;
class QSlider;
class QSpinBox;
class QTimer;
class QFrame;
class QLabel;
class QPushButton;
class QProcess;
namespace ShapeCorners {

class SurfacePreview;
class SurfacePage final : public QWidget {
    Q_OBJECT
public:
    explicit SurfacePage(QWidget *parent=nullptr);
    ~SurfacePage() override;
    void reload(const QJsonObject &windows);
    bool changed() const;
    bool busy() const;
    void defaults();
    void applyCurrent();
protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched,QEvent *event) override;
Q_SIGNALS:
    void edited();
    void advancedRequested(bool showBlur);
private:
    std::array<QJsonObject,3> saved, draft, original;
    std::array<QString,3> messages;
    std::array<bool,3> pending{};
    QCheckBox *master, *live, *maximized, *tiled, *fullscreen;
    QLabel *masterInfo, *previewSummary, *pageTitle;
    std::array<EditHistory, 3> history;
    QPushButton *undo, *redo;
    QWidget *controls, *brand, *surfaceLinks;
    QFrame *stateDivider;
    QScrollArea *scroll;
    QBoxLayout *workspace, *rail;
    QComboBox *surfacePicker;
    std::array<QShortcut *,3> compactShortcuts;
    QPushButton *blurLink;
    bool enabled = true;
    bool switching = false;
    QString switchError;
    QTimer *delay;
    QSlider *slider;
    QSpinBox *amount;
    QLabel *amountLabel;
    bool windowsLive = false;
    void edit();
    bool automatic(int tab) const;
    bool previewOnly(int tab) const;
    bool canApply(int tab) const;
    void submit(int tab);
    void drain();
    void completed(bool success, const QString &message);
    QButtonGroup *tabs,*corners,*finish,*comparison;
    QLabel *powerState,*changes,*scope,*custom;
    QPushButton *apply,*reset,*more,*repair;
    SurfacePreview *preview;
    QProcess *process;
    QPointer<QWidget> host;
    int selected=0,applying=-1;
    QJsonObject readSurfaceState();
    bool themeActive = false;
    bool available = false;
    bool shared = false;
    bool canRepair = false;
    bool repairing = false;
    bool needsRelogin = false;
    QJsonObject submitted;
    void refresh();
    void setCorner(int index);
    void setFinish(int index);
    QString cornerName(const QJsonObject &value) const;
    QString finishName(const QJsonObject &value) const;
};
}
