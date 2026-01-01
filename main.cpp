#include "mainwindow.h"

#include <QApplication>
#include <QLocale>
#include <QTranslator>

/*
 * 主函数入口
 * @param argc 命令行参数个数
 * @param argv 命令行参数数组
 * @return 程序执行状态码
 */
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "DEMO0_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }
    MainWindow w;
    w.show();

    return a.exec();

}


