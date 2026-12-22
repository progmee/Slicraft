#include "window.h"

#include <QApplication>
#include <QLocale>
#include <QTranslator>

using namespace std;

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // QSettings keys the appearance preference off these; without them it
    // would write to an "unknown organization" file.
    QCoreApplication::setOrganizationName("Slicraft");
    QCoreApplication::setApplicationName("Slicraft");

    a.setWindowIcon(QIcon(":/assets/icons/icon-256.png"));

    // The stylesheet is a template, not a finished sheet: Window owns a Theme
    // that picks a palette, expands the tokens and applies the result.

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "Slicraft_" + QLocale(locale).name();
        if (translator.load(":/assets/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }

    Window w;
    w.show();
    return a.exec();
}
