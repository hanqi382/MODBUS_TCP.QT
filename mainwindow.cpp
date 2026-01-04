#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <QDebug>
#include <QTextStream>
#include <QFile>
#include <QPlainTextEdit.h>
#include <QFileDialog.h>
#include <QDir.h>
#include <QTimer>

QString IP = "127.0.0.1";

MainWindow::MainWindow(QWidget *parent)
        : QMainWindow(parent)
        , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    plainTextEdit = ui->xiaoxi;  // 关联UI中的控件

    execTimer = new QTimer(this);
    connect(execTimer,&QTimer::timeout,this,&MainWindow::execSingleLine);
    execTimer->setInterval(200);
    execTimer->stop();

    modbusClient = new QModbusTcpClient(this);
    modbusClient->setConnectionParameter(QModbusDevice::NetworkPortParameter, 502);
    modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter, IP);

    connect(ui->pushButton, SIGNAL(clicked()), this, SLOT(input()));
    connect(ui->readtext, SIGNAL(clicked()), this, SLOT(on_btnSelectPath_clicked()));
    connect(ui->jbbut,SIGNAL(clicked()), this, SLOT(on_pushButton_Start_clicked()));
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
    }else if(text.startsWith("setip")){
        IP = text.mid(6);
        plainTextEdit->appendPlainText("IP已更新为: " + IP);
    }else if(text.startsWith("write")){
        QStringList parts = text.split(" ");
        if (parts.size() == 3) {
            bool ok1,ok2;
            int start = parts[1].toInt(&ok1);
            int value = parts[2].toInt(&ok2);
            if (ok1&ok2){
                QVector<quint16> values;
                values.append(static_cast<quint16>(value));
                writeIO(start,values);
            }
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




void MainWindow::writeIO(int startAddress, const QVector<quint16>& values)
{
    plainTextEdit->appendPlainText("尝试写入地址 " + QString::number(startAddress) +
                                   " 的 " + QString::number(values.size()) + " 个寄存器");

    if (modbusClient->state() != QModbusDevice::ConnectedState) {
        plainTextEdit->appendPlainText("PLC未连接，当前状态: " + QString::number(modbusClient->state()));
        return;
    }

    QModbusDataUnit writeUnit(QModbusDataUnit::HoldingRegisters, startAddress, values.size());
    for (int i = 0; i < values.size(); ++i) {
        writeUnit.setValue(i, values[i]);
    }

    QModbusReply *reply = modbusClient->sendWriteRequest(writeUnit, 1);
    if (!reply) {
        plainTextEdit->appendPlainText("写入请求失败: " + modbusClient->errorString());
        return;
    }

    connect(reply, &QModbusReply::finished, this, [this, reply]() {
        if (reply->error() != QModbusDevice::NoError) {
            plainTextEdit->appendPlainText("写入失败: " + reply->errorString());
        } else {
            plainTextEdit->appendPlainText("写入成功");
        }
        reply->deleteLater();
    });
}


void MainWindow::on_btnSelectPath_clicked() {
    // 弹出文件选择框获取路径
    QString filePath = QFileDialog::getOpenFileName(
            this,
            "选择TXT文件",
            QDir::currentPath(),
            "文本文件 (*.txt);;所有文件 (*.*)"
    );

    if (!filePath.isEmpty()) {
        // 1. 填路径到LineEdit
        ui->lineEditPath->setText(filePath);

        // 2. 读取TXT内容并显示到text
        QFile file(filePath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            QString content = in.readAll();
            ui->text->setPlainText(content);

            // 仅保存脚本内容，不启动定时器（核心修改：移除自动启动逻辑）
            fullScript = content;
            // 初始化执行位置（为后续启动做准备）
            currentPos = 0;

            plainTextEdit->appendPlainText("=== TXT文件已加载，点击启动按钮执行指令 ===");
            file.close();
        } else {
            // 打开失败提示
            ui->text->setPlainText("文件打开失败：" + file.errorString());
        }
    }
}



void MainWindow::on_pushButton_Start_clicked()
{
    // 1. 判断TXT脚本是否已加载（避免未选文件就启动）
    if (fullScript.isEmpty()) {
        plainTextEdit->appendPlainText("警告：请先选择并加载TXT文件后再启动执行！");
        return;
    }

    // 2. 判断是否已在执行中（避免重复点击启动）
    if (execTimer->isActive()) {
        plainTextEdit->appendPlainText("提示：指令正在执行中，无需重复启动！");
        return;
    }

    // 3. 初始化执行位置（支持多次启动，每次都从头开始执行）
    currentPos = 0;

    // 4. 启动定时器，开始执行指令
    execTimer->start();
    execSingleLine();
    plainTextEdit->appendPlainText("=== 手动启动TXT脚本执行 ===");
}

void MainWindow::execSingleLine() {
    // 1. 原有逻辑：判断脚本是否执行完毕
    if (currentPos >= fullScript.length()) {
        execTimer->stop();
        ui->xiaoxi->appendPlainText("=== 脚本执行完成 ===");
        currentPos = 0;
        return;
    }

    // 2. 新增核心：逐行提取TXT中的指令（以换行符为分隔）
    int endPos = fullScript.indexOf('\n', currentPos);
    // 处理最后一行（无换行符的情况，直接取到字符串末尾）
    if (endPos == -1) {
        endPos = fullScript.length();
    }

    // 提取当前行指令，并去除前后空格/制表符（避免格式问题导致指令无效）
    QString lineCmd = fullScript.mid(currentPos, endPos - currentPos).trimmed();
    // 移动执行位置到下一行的起始处（关键：实现逐行遍历）
    currentPos = endPos + 1;

    // 3. 跳过空行（避免执行无效的空指令）
    if (lineCmd.isEmpty()) {
        return;
    }

    // 4. 日志打印当前执行的指令（方便调试，确认指令是否被提取）
    plainTextEdit->appendPlainText("正在发送指令：" + lineCmd);

    // 5. 核心：解析指令并调用对应函数（逐个发送指令到PLC，复用你原有逻辑）
    if (lineCmd == "connect") {
        // 发送连接指令
        connectToPLC();
    } else if (lineCmd.startsWith("read")) {
        // 解析并发送读取指令
        QStringList parts = lineCmd.split(" ");
        if (parts.size() == 3) {
            int start = parts[1].toInt();
            int count = parts[2].toInt();
            readIO(start, count); // 调用你的读取函数，发送读取指令
        } else {
            plainTextEdit->appendPlainText("错误：read指令格式无效，正确格式：read 起始地址 数量");
        }
    } else if (lineCmd.startsWith("setip")) {
        // 解析并发送IP修改指令
        if (lineCmd.length() > 6) {
            IP = lineCmd.mid(6).trimmed();
            modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter, IP);
            plainTextEdit->appendPlainText("IP已更新为: " + IP);
        } else {
            plainTextEdit->appendPlainText("错误：setip指令格式无效，正确格式：setip 目标IP");
        }
    } else if (lineCmd.startsWith("write")) {
        // 解析并发送写入指令
        QStringList parts = lineCmd.split(" ");
        if (parts.size() == 3) {
            bool ok1,ok2;
            int start = parts[1].toInt(&ok1);
            int value = parts[2].toInt(&ok2);
            if (ok1 && ok2){
                QVector<quint16> values;
                values.append(static_cast<quint16>(value));
                writeIO(start, values); // 调用你的写入函数，发送写入指令
            } else {
                plainTextEdit->appendPlainText("错误：write指令参数必须为整数");
            }
        } else {
            plainTextEdit->appendPlainText("错误：write指令格式无效，正确格式：write 起始地址 数值");
        }
    } else {
        // 未知指令提示
        plainTextEdit->appendPlainText("警告：未知指令，跳过发送 - " + lineCmd);
    }
}