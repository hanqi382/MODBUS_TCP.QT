#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <QDebug>

#include <QPlainTextEdit>
MainWindow::MainWindow(QWidget *parent)
        : QMainWindow(parent)
        , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    plainTextEdit = ui->xiaoxi;  // 关联UI中的控件

    modbusClient = new QModbusTcpClient(this);
    modbusClient->setConnectionParameter(QModbusDevice::NetworkPortParameter, 502);
    modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter, "127.0.0.1");

    connect(ui->pushButton, SIGNAL(clicked()), this, SLOT(input()));
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::print()
{
    qDebug() <<"hello";
}

void MainWindow::input()
{
    QString text = ui->line_text->toPlainText();
    TEXT += text + "\n";
    plainTextEdit->setPlainText(TEXT);

    if (text == "connect") {
        connectToPLC();
    }
    else if (text.startsWith("read")) {
        QStringList parts = text.split(" ");
        if (parts.size() == 3) {
            int start = parts[1].toInt();
            int count = parts[2].toInt();
            readIO(start, count);
        }
    }
}


void MainWindow::connectToPLC()
{
    // 添加状态变化信号连接
    connect(modbusClient, &QModbusClient::stateChanged, this, [this](QModbusDevice::State) {
        if (modbusClient->state() == QModbusDevice::ConnectedState) {
            plainTextEdit->appendPlainText("成功连接到PLC");
        } else if (modbusClient->state() == QModbusDevice::UnconnectedState) {
            plainTextEdit->appendPlainText("与PLC断开连接");
        }
    });

    if (!modbusClient->connectDevice()) {
        plainTextEdit->appendPlainText("连接PLC失败: " + modbusClient->errorString());
    }
}


void MainWindow::readIO(int startAddress, int quantity)
{
    plainTextEdit->appendPlainText("尝试读取地址 " + QString::number(startAddress) +
                                   " 的 " + QString::number(quantity) + " 个保持寄存器");

    if (modbusClient->state() != QModbusDevice::ConnectedState) {
        plainTextEdit->appendPlainText("PLC未连接，当前状态: " + QString::number(modbusClient->state()));
        return;
    }

    // 修改为HoldingRegisters类型（功能码03）
    QModbusDataUnit readUnit(QModbusDataUnit::HoldingRegisters, startAddress, quantity);
    QModbusReply *reply = modbusClient->sendReadRequest(readUnit, 1);

    if (!reply) {
        plainTextEdit->appendPlainText("读取请求失败: " + modbusClient->errorString());
        return;
    }

    connect(reply, &QModbusReply::finished, this, [this, reply]() {
        if (reply->error() != QModbusDevice::NoError) {
            plainTextEdit->appendPlainText("读取失败: " + reply->errorString());
            plainTextEdit->appendPlainText("异常代码: " + QString::number(reply->rawResult().exceptionCode()));
        } else {
            const QModbusDataUnit unit = reply->result();
            for (uint i = 0; i < unit.valueCount(); i++) {
                plainTextEdit->appendPlainText(QString("寄存器 %1 值: %2")
                                                       .arg(unit.startAddress() + i)
                                                       .arg(unit.value(i)));
            }
        }
        reply->deleteLater();
    });
}




