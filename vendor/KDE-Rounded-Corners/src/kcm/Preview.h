#pragma once

#include <QImage>
#include <QJsonObject>
#include <QVariantAnimation>
#include <QWidget>

class QPainterPath;

namespace ShapeCorners {
void paintWallpaper(QPainter &p, const QRectF &bounds, bool dark);
QPainterPath previewCornerPath(QRectF box, double radius, double squircleBlend);

void paintPreviewOutlines(QPainter &p, const QRectF &card, double radius, double blend,
                          const QJsonObject &windows, const QPalette &palette,
                          double focus, double zoom = 1);

// A local illustration only: never changes KWin or desktop configuration.
class Preview final : public QWidget {
public:
    explicit Preview(QWidget *parent = nullptr);
    void setState(const QJsonObject &windows, const QJsonObject &popups, bool inactive,
                  int state, int type, const QString &application, double zoom);
    void replayFocus();
    void replayMotion();
    QString explanation() const;
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QJsonObject windows, popups;
    QImage backdrop, blurred;
    bool darkBackdrop = false;
    QString application;
    int state = 0, type = 0;
    double zoom = 1, focus = 0, motion = 1;
    bool inactive = false;
    QVariantAnimation focusAnimation, motionAnimation;
    bool eligible() const;
    bool skipRound() const;
    bool skipOutline() const;
    double number(const QString &active, const QString &inactive) const;
};
}
