#include "window.h"

#include <QApplication>
#include <QLocale>
#include <QTranslator>

using namespace std;

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    a.setWindowIcon(QIcon(":/assets/icons/icon-256.png"));

    // Connect style to UI
    QFile file(":/assets/styles/customStyle.qss");
    file.open(QFile::ReadOnly);
    qApp->setStyleSheet(file.readAll());
    file.close();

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
