#include "window.h"
#include "ui_window.h"

Window::Window(QWidget *parent)
    : QMainWindow(parent),
    ui(new Ui::Window)
{
    ui->setupUi(this);

    // Plain QWidget containers ignore stylesheet backgrounds until they are
    // told to paint themselves through the style.
    ui->ParamsWidget->setAttribute(Qt::WA_StyledBackground, true);
    ui->PropertiesWidget->setAttribute(Qt::WA_StyledBackground, true);

    qApp->installTranslator(&translator); // Install translator to application

    connect(ui->actionSupportUs, &QAction::triggered, this, &Window::redirectToBrowser);
    connect(ui->actionOpenImage, &QAction::triggered, this, &Window::onActionOpenImage);
    connect(ui->actionSave, &QAction::triggered, this, &Window::onActionSaveImage);

    connect(ui->actionEnglish, &QAction::triggered, this, [this]() {
        applyTranslation("en_US");
    });
    connect(ui->actionFrench, &QAction::triggered, this, [this]() {
        applyTranslation("fr_FR");
    });

    themeGroup = new QActionGroup(this);
    themeGroup->setExclusive(true);
    themeGroup->addAction(ui->actionThemeSystem);
    themeGroup->addAction(ui->actionThemeDark);
    themeGroup->addAction(ui->actionThemeLight);

    connect(ui->actionThemeSystem, &QAction::triggered, this, [this]() {
        theme.setMode(Theme::Mode::System);
    });
    connect(ui->actionThemeDark, &QAction::triggered, this, [this]() {
        theme.setMode(Theme::Mode::Dark);
    });
    connect(ui->actionThemeLight, &QAction::triggered, this, [this]() {
        theme.setMode(Theme::Mode::Light);
    });

    connect(&theme, &Theme::changed, this, &Window::syncTheme);
    syncTheme();
}

void Window::syncTheme()
{
    const ThemePalette& palette = theme.palette();

    ui->ImageViewer->setCanvasColours(QColor(palette.canvasBase), QColor(palette.canvasAlt));

    switch (theme.mode()) {
    case Theme::Mode::System: ui->actionThemeSystem->setChecked(true); break;
    case Theme::Mode::Dark:   ui->actionThemeDark->setChecked(true);   break;
    case Theme::Mode::Light:  ui->actionThemeLight->setChecked(true);  break;
    }
}

void Window::applyTranslation(const QString& langCode) {
    qApp -> removeTranslator(&translator);

    QString path = translationsPath + langCode + ".qm";

    if (translator.load(path)) {
        qApp->installTranslator(&translator);
        ui->retranslateUi(this);
    }
    else {
        qWarning() << "Failed to load a translation";
    }
}

Window::~Window()
{
    delete ui;
}

QImage Window::loadImage(const QString& path)
{
    if (path.isEmpty()) {
        qWarning() << "Incorrect path for loadImage.";
        return QImage();
    }

    QImage __image(path);

    if (__image.isNull()) {
        qWarning() << "Failed to load image:" << path;
    }

    return __image;
}

void Window::onActionOpenImage()
{
    QString path = QFileDialog::getOpenFileName(
        this,
        tr("Open Image"),
        QString(),
        tr("Images (*.png *.jpg *.jpeg *.bmp)")
        );

    image = loadImage(path);

    if (image.isNull()) {
        return;
    }

    rendered = image;
    ui->ImageViewer->renderImage(image);
}

void Window::onActionSaveImage()
{
    if (rendered.isNull()) {
        qWarning() << "Cannot save: no image is loaded.";
        return;
    }

    // The same filter string as the open dialog, deliberately: it is one
    // translatable source string instead of two saying the same thing.
    QString path = QFileDialog::getSaveFileName(
        this,
        tr("Save Image"),
        QString(),
        tr("Images (*.png *.jpg *.jpeg *.bmp)")
        );

    if (path.isEmpty()) {
        return;
    }

    // QImage::save picks the format from the extension, so a name typed
    // without one fails with nothing to explain why.
    if (QFileInfo(path).suffix().isEmpty()) {
        path += ".png";
    }

    if (!rendered.save(path)) {
        qWarning() << "Failed to save image:" << path;
    }
}

void Window::redirectToBrowser()
{
    QDesktopServices::openUrl(url);
}

SLICConfig Window::getConfig()
{
    SLICConfig config(
        ui->IterationsBox->value(),
        ui->SpacingBox->value(),
        ui->CompactnessBox->value(),
        ui->BoundariesBox->isChecked(),
        ui->AverageBox->isChecked()
        );

    return config;
}

void Window::on_ApplyButton_clicked()
{
    if (image.isNull()) {
        qWarning() << "Cannot apply SLIC: no image loaded.";
        return;
    }

    SLICConfig config = getConfig();
    slic.setConfig(config);

    SLICOutput output = slic.apply(image);

    if (!output.isValide()) {
        qWarning() << "SLIC produced no labels.";
        return;
    }

    // The two display modes stack: flatten the superpixels first, then trace
    // the boundaries over whatever came out. With neither checked the original
    // is rendered back, which is how the user clears the overlay.
    QImage result = config.fillAverage ? fillAverageColour(output, image) : image;

    if (config.showBoundaries) {
        result = drawBoundaries(output, result, boundaryColour);
    }

    rendered = result;
    ui->ImageViewer->renderImage(result);
}
