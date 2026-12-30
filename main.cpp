#include "mainwindow.h"

#include <QApplication>
#include <QFile>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // Стили из style.qss рядом с исполняемым файлом: пользователь может
    // править файл и видеть результат без пересборки.
    {
        const QString qssPath = QCoreApplication::applicationDirPath() + "/style.qss";
        QFile qss(qssPath);
        if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
            a.setStyleSheet(QString::fromUtf8(qss.readAll()));
        }
    }

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "ImageProcessingStudio_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }
    MainWindow w;
    w.show();
    return QApplication::exec();
}
