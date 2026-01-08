/********************************************************************************
** Form generated from reading UI file 'mainwindow.ui'
**
** Created by: Qt User Interface Compiler version 6.10.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QWidget *centralwidget;
    QPushButton *pushButton;
    QPlainTextEdit *xiaoxi;
    QTextEdit *line_text;
    QPushButton *readtext;
    QTextEdit *lineEditPath;
    QPlainTextEdit *text;
    QPushButton *Save;
    QPushButton *jbbut;
    QLabel *label;
    QLabel *label_2;
    QMenuBar *menubar;
    QStatusBar *statusbar;

    void setupUi(QMainWindow *MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName("MainWindow");
        MainWindow->resize(924, 600);
        centralwidget = new QWidget(MainWindow);
        centralwidget->setObjectName("centralwidget");
        pushButton = new QPushButton(centralwidget);
        pushButton->setObjectName("pushButton");
        pushButton->setGeometry(QRect(40, 420, 141, 31));
        xiaoxi = new QPlainTextEdit(centralwidget);
        xiaoxi->setObjectName("xiaoxi");
        xiaoxi->setGeometry(QRect(40, 130, 391, 201));
        line_text = new QTextEdit(centralwidget);
        line_text->setObjectName("line_text");
        line_text->setGeometry(QRect(40, 360, 391, 31));
        readtext = new QPushButton(centralwidget);
        readtext->setObjectName("readtext");
        readtext->setGeometry(QRect(480, 410, 111, 31));
        lineEditPath = new QTextEdit(centralwidget);
        lineEditPath->setObjectName("lineEditPath");
        lineEditPath->setGeometry(QRect(470, 360, 391, 31));
        text = new QPlainTextEdit(centralwidget);
        text->setObjectName("text");
        text->setGeometry(QRect(470, 20, 391, 321));
        Save = new QPushButton(centralwidget);
        Save->setObjectName("Save");
        Save->setGeometry(QRect(760, 420, 83, 26));
        jbbut = new QPushButton(centralwidget);
        jbbut->setObjectName("jbbut");
        jbbut->setGeometry(QRect(280, 420, 141, 31));
        label = new QLabel(centralwidget);
        label->setObjectName("label");
        label->setGeometry(QRect(180, 10, 111, 51));
        label_2 = new QLabel(centralwidget);
        label_2->setObjectName("label_2");
        label_2->setGeometry(QRect(740, 500, 54, 16));
        MainWindow->setCentralWidget(centralwidget);
        menubar = new QMenuBar(MainWindow);
        menubar->setObjectName("menubar");
        menubar->setGeometry(QRect(0, 0, 924, 33));
        MainWindow->setMenuBar(menubar);
        statusbar = new QStatusBar(MainWindow);
        statusbar->setObjectName("statusbar");
        MainWindow->setStatusBar(statusbar);

        retranslateUi(MainWindow);

        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow *MainWindow)
    {
        MainWindow->setWindowTitle(QCoreApplication::translate("MainWindow", "MainWindow", nullptr));
        pushButton->setText(QCoreApplication::translate("MainWindow", "\345\217\221\351\200\201", nullptr));
        readtext->setText(QCoreApplication::translate("MainWindow", "\350\256\276\347\275\256\350\267\257\345\276\204", nullptr));
        Save->setText(QCoreApplication::translate("MainWindow", "Save", nullptr));
        jbbut->setText(QCoreApplication::translate("MainWindow", "\350\204\232\346\234\254\346\211\247\350\241\214", nullptr));
        label->setText(QCoreApplication::translate("MainWindow", "MODBUS_TCP\345\267\245\345\205\267", nullptr));
        label_2->setText(QCoreApplication::translate("MainWindow", "\351\237\251\347\220\246", nullptr));
    } // retranslateUi

};

namespace Ui {
    class MainWindow: public Ui_MainWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H
