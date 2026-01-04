#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPlainTextEdit>
#include <QModbusTcpClient>  // 用于Modbus TCP客户端
#include <QTime>
#include <QString>
QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void print();
    void input();
    void connectToPLC();
    void readIO(int startAddress, int quantity);
    void writeIO(int startAddress, const QVector<quint16>& values);
    void on_btnSelectPath_clicked();

    void on_pushButton_Start_clicked();
    void execSingleLine();
private:
    QModbusTcpClient *modbusClient;
    Ui::MainWindow *ui;
    QString TEXT;
    QPlainTextEdit* plainTextEdit;
    QString fullScript; // 存储脚本的所有行
    int currentPos = 0;     // 当前执行的行号
    QTimer *execTimer;    // 驱动逐行执行的定时器

};


#endif
