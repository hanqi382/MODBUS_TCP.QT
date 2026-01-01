#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPlainTextEdit>
#include <QModbusTcpClient>  // 用于Modbus TCP客户端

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
private:
    QModbusTcpClient *modbusClient;
    Ui::MainWindow *ui;
    QString TEXT;
    QPlainTextEdit* plainTextEdit;

};



#endif // MAINWINDOW_H
