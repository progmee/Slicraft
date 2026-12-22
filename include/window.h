#ifndef WINDOW_H
#define WINDOW_H

#include <QMainWindow>
#include <QActionGroup>
#include <QFileDialog>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QImage>
#include <QDebug>
#include <QTranslator>

#include "slic.h"
#include "theme.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class Window;
}
QT_END_NAMESPACE

class Window : public QMainWindow
{
    Q_OBJECT

private slots:
    void onActionOpenImage();
    void onActionSaveImage();
    void on_ApplyButton_clicked();
public:
    Window(QWidget *parent = nullptr);
    ~Window();

private:
    const QUrl url = QUrl("https://github.com/progmee/Slicraft");
    const QString translationsPath = ":/assets/i18n/Slicraft_";

    // White reads against both a photograph and a flattened superpixel fill;
    // a tinted colour only works against one of them.
    const QRgb boundaryColour = qRgb(255, 255, 255);

    QImage image;

    // What the viewer is currently showing: the source after Open, the
    // composed result after Apply. Saving writes this rather than `image`,
    // so what lands on disk is what is on screen.
    QImage rendered;

    SLIC slic;
    QTranslator translator;
    Theme theme;
    QActionGroup* themeGroup = nullptr;

    Ui::Window *ui;

    QImage loadImage(const QString& path);
    SLICConfig getConfig();
    void redirectToBrowser();

    void applyTranslation(const QString& langCode);
    void syncTheme();
};

#endif // WINDOW_H
