#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <QDebug>
#include <QTextStream>
#include <QFile>
#include <QPlainTextEdit>
#include <QFileDialog>
#include <QDir>
#include <QTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QModbusTcpClient>
#include <QModbusDataUnit>
#include <QModbusReply>

QString IP = "127.0.0.1";

MainWindow::MainWindow(QWidget *parent)
        : QMainWindow(parent)
        , ui(new Ui::MainWindow)
        , loopStartPos(0)
        , loopCount(0)
        , loopMaxCount(0)
        , isInLoop(false)
        , ifConditionResult(false)
        , isInDelay(false)
        , remainingDelayMs(0)
        , isInInfiniteLoop(false)
        , networkManager(new QNetworkAccessManager(this))
        , ifNestedCount(0)
        , whileNestedCount(0)
{
    ui->setupUi(this);
    plainTextEdit = ui->xiaoxi;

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

// 先确保在MainWindow类中声明了writeCoil函数（mainwindow.h）
// void writeCoil(int coilAddress, bool value);

void MainWindow::input()
{
    QString text = ui->line_text->toPlainText().trimmed(); // 去除首尾空格，避免空指令
    if (text.isEmpty()) { // 空输入直接返回
        plainTextEdit->appendPlainText("警告：输入指令不能为空！");
        return;
    }

    TEXT += text + "\n";
    plainTextEdit->setPlainText(TEXT);

    // AI指令处理
    if (text.startsWith("ai ")) {
        QString aiPrompt = text.mid(3).trimmed();
        if (aiPrompt.isEmpty()) {
            plainTextEdit->appendPlainText("警告：AI需求不能为空！格式示例：ai 生成连接AB PLC后写入线圈地址0为1");
        } else {
            callAiApiGenerateScript(aiPrompt);
        }
        ui->line_text->clear();
        return;
    }

    // 连接PLC指令
    if (text == "connect") {
        connectToPLC();
    }
        // 读取保持寄存器指令
    else if (text.startsWith("read ")) { // 加空格避免匹配read_to等指令
        QStringList parts = text.split(" ", Qt::SkipEmptyParts); // 跳过空元素，兼容多空格
        if (parts.size() == 3) {
            bool ok1, ok2;
            int start = parts[1].toInt(&ok1);
            int count = parts[2].toInt(&ok2);
            if (ok1 && ok2 && start >= 0 && count > 0) { // 增加地址和数量合法性检查
                readIO(start, count);
            } else {
                plainTextEdit->appendPlainText("错误：read指令参数无效！格式：read 起始地址(≥0) 数量(>0)");
            }
        } else {
            plainTextEdit->appendPlainText("错误：read指令格式错误！正确格式：read 起始地址 数量（如 read 0 1）");
        }
    }
        // ========== 新增：手动输入read_di指令 ==========
    else if (text.startsWith("read_di ")) {
        QStringList parts = text.split(" ", Qt::SkipEmptyParts);
        if (parts.size() == 3) {
            bool ok1, ok2;
            int start = parts[1].toInt(&ok1);
            int count = parts[2].toInt(&ok2);
            if (ok1 && ok2 && start >= 0 && count > 0) {
                readDiscreteInput(start, count);
            } else {
                plainTextEdit->appendPlainText("错误：read_di指令参数无效！格式：read_di 起始地址(≥0) 数量(>0)");
            }
        } else {
            plainTextEdit->appendPlainText("错误：read_di指令格式错误！正确格式：read_di 起始地址 数量（如 read_di 0 1）");
        }
    }
        // ========== 新增：手动输入read_coil指令 ==========
    else if (text.startsWith("read_coil ")) {
        QStringList parts = text.split(" ", Qt::SkipEmptyParts);
        if (parts.size() == 3) {
            bool ok1, ok2;
            int start = parts[1].toInt(&ok1);
            int count = parts[2].toInt(&ok2);
            if (ok1 && ok2 && start >= 0 && count > 0) {
                readCoil(start, count);
            } else {
                plainTextEdit->appendPlainText("错误：read_coil指令参数无效！格式：read_coil 起始地址(≥0) 数量(>0)");
            }
        } else {
            plainTextEdit->appendPlainText("错误：read_coil指令格式错误！正确格式：read_coil 起始地址 数量（如 read_coil 0 1）");
        }
    }
        // 设置IP指令
    else if (text.startsWith("setip ")) { // 加空格避免匹配setipxxx等错误指令
        QString ipStr = text.mid(6).trimmed(); // 去除IP前后空格
        if (!ipStr.isEmpty()) {
            IP = ipStr;
            // 同步更新modbusClient的IP，无需重新连接即可生效
            if (modbusClient) {
                modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter, IP);
            }
            plainTextEdit->appendPlainText("IP已更新为: " + IP);
        } else {
            plainTextEdit->appendPlainText("错误：setip指令参数无效！格式：setip PLC_IP（如 setip 192.168.1.100）");
        }
    }
        // 写入保持寄存器指令（针对寄存器，非物理IO）
    else if (text.startsWith("write ")) { // 加空格避免匹配write_coil等指令
        QStringList parts = text.split(" ", Qt::SkipEmptyParts);
        if (parts.size() == 3) {
            bool ok1, ok2;
            int start = parts[1].toInt(&ok1);
            int value = parts[2].toInt(&ok2);
            if (ok1 && ok2 && start >= 0) { // 地址合法性检查
                QVector<quint16> values;
                values.append(static_cast<quint16>(value));
                writeIO(start, values);
            } else {
                plainTextEdit->appendPlainText("错误：write指令参数无效！格式：write 起始地址(≥0) 整数值");
            }
        } else {
            plainTextEdit->appendPlainText("错误：write指令格式错误！正确格式：write 起始地址 数值（如 write 0 100）");
        }
    }
        // 新增：写入线圈指令（控制AB PLC物理IO）
    else if (text.startsWith("write_coil ")) {
        QStringList parts = text.split(" ", Qt::SkipEmptyParts);
        if (parts.size() == 3) {
            bool ok1, ok2;
            int coilAddr = parts[1].toInt(&ok1);
            int coilValue = parts[2].toInt(&ok2);
            // 线圈地址≥0，值只能是0或1
            if (ok1 && ok2 && coilAddr >= 0 && (coilValue == 0 || coilValue == 1)) {
                writeCoil(coilAddr, coilValue == 1);
            } else {
                plainTextEdit->appendPlainText("错误：write_coil指令参数无效！地址≥0，值只能是0或1");
            }
        } else {
            plainTextEdit->appendPlainText("错误：write_coil指令格式错误！正确格式：write_coil 线圈地址 0/1（如 write_coil 0 1）");
        }
    }
        // 未知指令提示
    else {
        plainTextEdit->appendPlainText("错误：未知指令！支持的指令：connect、setip、read、read_di、read_coil、write、write_coil、ai");
    }

    // 清空输入框（除AI指令外，其他指令执行后清空）
    ui->line_text->clear();
}

void MainWindow::connectToPLC()
{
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
    QString filePath = QFileDialog::getOpenFileName(
            this,
            "选择TXT文件",
            QDir::currentPath(),
            "文本文件 (*.txt);;所有文件 (*.*)"
    );

    if (!filePath.isEmpty()) {
        ui->lineEditPath->setText(filePath);

        QFile file(filePath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            QString content = in.readAll();
            ui->text->setPlainText(content);

            fullScript = content;
            currentPos = 0;

            plainTextEdit->appendPlainText("=== TXT文件已加载，点击启动按钮执行指令 ===");
            file.close();
        } else {
            ui->text->setPlainText("文件打开失败：" + file.errorString());
        }
    }
}

void MainWindow::on_pushButton_Start_clicked()
{
    if (fullScript.isEmpty()) {
        plainTextEdit->appendPlainText("警告：请先选择并加载TXT文件后再启动执行！");
        return;
    }

    if (execTimer->isActive()) {
        plainTextEdit->appendPlainText("提示：指令正在执行中，无需重复启动！");
        return;
    }

    // 重置所有状态（包括新增的栈结构）
    currentPos = 0;
    scriptVars.clear();
    scriptFloatVars.clear();
    isInLoop = false;
    loopCount = 0;
    loopMaxCount = 0;
    loopStartPos = 0;
    ifConditionResult = true;
    isInDelay = false;
    remainingDelayMs = 0;
    isInInfiniteLoop = false;
    ifBlockStack.clear();    // 清空if栈
    whileBlockStack.clear(); // 清空while栈
    ifNestedCount = 0;
    whileNestedCount = 0;

    execTimer->start();
    plainTextEdit->appendPlainText("=== 手动启动TXT脚本执行 ===");
}

void MainWindow::execSingleLine() {
    // 延迟逻辑
    if (isInDelay) {
        remainingDelayMs -= execTimer->interval();
        if (remainingDelayMs <= 0) {
            isInDelay = false;
            remainingDelayMs = 0;
            plainTextEdit->appendPlainText("=== 延迟结束，恢复脚本执行 ===");
        } else {
            // 注释掉频繁的延迟日志，避免刷屏
            // plainTextEdit->appendPlainText("延迟中，剩余时间：" + QString::number(remainingDelayMs) + " ms");
            return;
        }
    }

    // 脚本执行完毕判断
    if (currentPos >= fullScript.length()) {
        isInLoop = false;
        loopCount = 0;
        loopMaxCount = 0;
        isInDelay = false;
        remainingDelayMs = 0;
        isInInfiniteLoop = false;
        ifBlockStack.clear();
        whileBlockStack.clear();
        execTimer->stop();
        plainTextEdit->appendPlainText("=== 脚本执行完成 ===");
        currentPos = 0;
        return;
    }

    // 提取单行指令
    int endPos = fullScript.indexOf('\n', currentPos);
    if (endPos == -1) {
        endPos = fullScript.length();
    }
    QString lineCmd = fullScript.mid(currentPos, endPos - currentPos).trimmed();
    int currentLineStartPos = currentPos;
    currentPos = endPos + 1;

    // 跳过空行
    if (lineCmd.isEmpty()) {
        return;
    }

    // 打印当前指令
    plainTextEdit->appendPlainText("正在发送指令：" + lineCmd);

    // 拆分指令关键字
    QStringList cmdParts = lineCmd.split(" ", Qt::SkipEmptyParts);
    QString cmdKey;
    if (!cmdParts.isEmpty()) {
        cmdKey = cmdParts.first();
    }

    // ========== 通用辅助函数 ==========
    auto getValue = [this](const QString &str) -> int {
        if (scriptVars.contains(str)) {
            return scriptVars[str];
        }
        bool ok;
        int val = str.toInt(&ok);
        return ok ? val : -1;
    };

    auto getIntValue = [this](const QString &str) -> QPair<bool, int> {
        if (scriptVars.contains(str)) {
            return qMakePair(true, scriptVars[str]);
        }
        bool ok;
        int val = str.toInt(&ok);
        return qMakePair(ok, val);
    };

    auto getFloatValue = [this](const QString &str) -> QPair<bool, double> {
        if (scriptFloatVars.contains(str)) {
            return qMakePair(true, scriptFloatVars[str]);
        }
        if (scriptVars.contains(str)) {
            return qMakePair(true, (double)scriptVars[str]);
        }
        bool ok;
        double val = str.toDouble(&ok);
        return qMakePair(ok, val);
    };

    // ========== 1. 基础指令（delay/算术/赋值） ==========
    if (cmdKey == "delay") {
        if (cmdParts.size() == 2) {
            bool ok;
            int delayMs = cmdParts[1].toInt(&ok);
            if (ok && delayMs > 0) {
                isInDelay = true;
                remainingDelayMs = delayMs;
                plainTextEdit->appendPlainText("开始延迟：" + QString::number(delayMs) + " ms");
            } else {
                plainTextEdit->appendPlainText("错误：delay指令参数无效，需传入正整数毫秒数 - " + lineCmd);
            }
        } else {
            plainTextEdit->appendPlainText("错误：delay指令格式无效，正确格式：delay 毫秒数（如 delay 1000）");
        }
        return;
    }

    // 整数算术指令
    if (cmdKey == "add" || cmdKey == "sub" || cmdKey == "mul" || cmdKey == "div" || cmdKey == "mod") {
        if (cmdParts.size() == 4) {
            QString op1Str = cmdParts[1];
            QString op2Str = cmdParts[2];
            QString resVar = cmdParts[3];

            auto op1 = getIntValue(op1Str);
            auto op2 = getIntValue(op2Str);
            if (op1.first && op2.first) {
                int result = 0;
                if (cmdKey == "add") result = op1.second + op2.second;
                else if (cmdKey == "sub") result = op1.second - op2.second;
                else if (cmdKey == "mul") result = op1.second * op2.second;
                else if (cmdKey == "div") {
                    if (op2.second == 0) {
                        plainTextEdit->appendPlainText("错误：div指令除数不能为0 - " + lineCmd);
                        return;
                    }
                    result = op1.second / op2.second;
                }
                else if (cmdKey == "mod") {
                    if (op2.second == 0) {
                        plainTextEdit->appendPlainText("错误：mod指令除数不能为0 - " + lineCmd);
                        return;
                    }
                    result = op1.second % op2.second;
                }

                scriptVars[resVar] = result;
                plainTextEdit->appendPlainText(QString("整数%1成功：%2 %3 %4 = %5（存入变量 %6）")
                                                       .arg(cmdKey).arg(op1Str).arg(cmdKey).arg(op2Str).arg(result).arg(resVar));
            } else {
                plainTextEdit->appendPlainText("错误：" + cmdKey + "指令操作数无效（需为整数变量/整数常量） - " + lineCmd);
            }
        } else {
            plainTextEdit->appendPlainText("错误：" + cmdKey + "指令格式无效，正确格式：" + cmdKey + " 操作数1 操作数2 结果变量（如 " + cmdKey + " a 5 res）");
        }
        return;
    }

    // 浮点算术指令
    if (cmdKey == "add_float" || cmdKey == "sub_float" || cmdKey == "mul_float" || cmdKey == "div_float") {
        if (cmdParts.size() == 4) {
            QString op1Str = cmdParts[1];
            QString op2Str = cmdParts[2];
            QString resVar = cmdParts[3];

            auto op1 = getFloatValue(op1Str);
            auto op2 = getFloatValue(op2Str);
            if (op1.first && op2.first) {
                double result = 0;
                if (cmdKey == "add_float") result = op1.second + op2.second;
                else if (cmdKey == "sub_float") result = op1.second - op2.second;
                else if (cmdKey == "mul_float") result = op1.second * op2.second;
                else if (cmdKey == "div_float") {
                    if (qFuzzyCompare(op2.second, 0.0)) {
                        plainTextEdit->appendPlainText("错误：div_float指令除数不能为0 - " + lineCmd);
                        return;
                    }
                    result = op1.second / op2.second;
                }

                scriptFloatVars[resVar] = result;
                plainTextEdit->appendPlainText(QString("浮点%1成功：%2 %3 %4 = %5（存入变量 %6，保留2位小数）")
                                                       .arg(cmdKey.left(3)).arg(op1Str).arg(cmdKey.left(3)).arg(op2Str).arg(result, 0, 'f', 2).arg(resVar));
            } else {
                plainTextEdit->appendPlainText("错误：" + cmdKey + "指令操作数无效（需为变量/浮点/整数常量） - " + lineCmd);
            }
        } else {
            plainTextEdit->appendPlainText("错误：" + cmdKey + "指令格式无效，正确格式：" + cmdKey + " 操作数1 操作数2 结果变量（如 " + cmdKey + " a 2.5 res）");
        }
        return;
    }

    // 赋值指令
    if (cmdKey == "mov" || cmdKey == "set") {
        if (cmdParts.size() == 3) {
            QString varName = cmdParts[1];
            bool ok;
            int varValue = cmdParts[2].toInt(&ok);
            if (ok) {
                scriptVars[varName] = varValue;
                plainTextEdit->appendPlainText(QString("%1 赋值成功：%2 = %3").arg(cmdKey).arg(varName).arg(varValue));
            } else {
                plainTextEdit->appendPlainText("错误：" + cmdKey + "指令参数无效，数值必须为整数 - " + lineCmd);
            }
        } else {
            plainTextEdit->appendPlainText("错误：" + cmdKey + "指令格式无效，正确格式：" + cmdKey + " 变量名 数值（如 " + cmdKey + " a 10）");
        }
        return;
    }

    // ========== 2. IF/ENDIF指令 ==========
    if (cmdKey == "if") {
        if (cmdParts.size() == 4) {
            IfBlock ifBlock;
            ifBlock.startPos = currentLineStartPos;
            // 修复：用栈大小作为嵌套层级
            ifBlock.nestedLevel = ifBlockStack.size() + 1;

            // 解析左值
            QString leftStr = cmdParts[1];
            int leftValue = getValue(leftStr);
            if (leftValue == -1) {
                plainTextEdit->appendPlainText("错误：if指令左值无效（非变量/非整数） - " + lineCmd);
                ifBlock.conditionResult = false;
                ifBlockStack.push(ifBlock);
                return;
            }

            // 解析右值
            QString rightStr = cmdParts[3];
            int rightValue = getValue(rightStr);
            if (rightValue == -1) {
                plainTextEdit->appendPlainText("错误：if指令右值无效（非变量/非整数） - " + lineCmd);
                ifBlock.conditionResult = false;
                ifBlockStack.push(ifBlock);
                return;
            }

            // 解析比较符
            QString op = cmdParts[2];
            bool condition = false;
            if (op == "==") condition = (leftValue == rightValue);
            else if (op == "!=") condition = (leftValue != rightValue);
            else if (op == ">") condition = (leftValue > rightValue);
            else if (op == "<") condition = (leftValue < rightValue);
            else if (op == ">=") condition = (leftValue >= rightValue);
            else if (op == "<=") condition = (leftValue <= rightValue);
            else {
                plainTextEdit->appendPlainText("错误：if指令比较符无效，支持 ==/!=/>/</>=/<=");
                condition = false;
            }

            ifBlock.conditionResult = condition;
            ifBlockStack.push(ifBlock);
            plainTextEdit->appendPlainText("if条件判断结果：" + lineCmd + " → " + (condition ? "成立" : "不成立"));
        } else {
            plainTextEdit->appendPlainText("错误：if指令格式无效，正确格式：if 左值 比较符 右值");
            IfBlock ifBlock;
            ifBlock.conditionResult = false;
            ifBlock.nestedLevel = ifBlockStack.size() + 1;
            ifBlockStack.push(ifBlock);
        }
        return;
    }

    if (cmdKey == "endif") {
        if (ifBlockStack.isEmpty()) {
            plainTextEdit->appendPlainText("错误：endif无匹配的if指令！");
            return;
        }
        IfBlock popedBlock = ifBlockStack.pop();
        plainTextEdit->appendPlainText("endif：结束if块（嵌套层级：" + QString::number(popedBlock.nestedLevel) + "）");
        return;
    }

    // if条件不成立时跳过指令
    if (!ifBlockStack.isEmpty()) {
        IfBlock topBlock = ifBlockStack.top();
        if (!topBlock.conditionResult) {
            plainTextEdit->appendPlainText("if条件不成立，跳过指令：" + lineCmd);
            return;
        }
    }

    // ========== 3. WHILE/ENDWHILE指令 ==========
    if (cmdKey == "while") {
        WhileBlock whileBlock;
        whileBlock.startPos = currentLineStartPos;
        whileBlock.nestedLevel = whileBlockStack.size() + 1;

        // 无限循环 while 1
        if (cmdParts.size() == 2 && cmdParts[1] == "1") {
            whileBlock.isInfinite = true;
            whileBlock.loopCondition = true;
            whileBlockStack.push(whileBlock);
            isInInfiniteLoop = true;
            plainTextEdit->appendPlainText("进入无限循环（while 1），等待endwhile标记");
            return;
        }

        // 条件while循环
        if (cmdParts.size() != 4) {
            plainTextEdit->appendPlainText("错误：while指令格式无效，支持：while 1 或 while 左值 比较符 右值");
            whileBlock.isInfinite = false;
            whileBlock.loopCondition = false;
            whileBlockStack.push(whileBlock);
            return;
        }

        // 解析条件
        int leftValue = getValue(cmdParts[1]);
        int rightValue = getValue(cmdParts[3]);
        if (leftValue == -1 || rightValue == -1) {
            plainTextEdit->appendPlainText("错误：while指令操作数无效（非变量/非整数） - " + lineCmd);
            whileBlock.loopCondition = false;
            whileBlockStack.push(whileBlock);
            return;
        }

        QString op = cmdParts[2];
        bool loopCondition = false;
        if (op == "==") loopCondition = (leftValue == rightValue);
        else if (op == "!=") loopCondition = (leftValue != rightValue);
        else if (op == ">") loopCondition = (leftValue > rightValue);
        else if (op == "<") loopCondition = (leftValue < rightValue);
        else if (op == ">=") loopCondition = (leftValue >= rightValue);
        else if (op == "<=") loopCondition = (leftValue <= rightValue);
        else {
            plainTextEdit->appendPlainText("错误：while指令比较符无效");
            loopCondition = false;
        }

        whileBlock.isInfinite = false;
        whileBlock.loopCondition = loopCondition;
        whileBlockStack.push(whileBlock);

        if (!loopCondition) {
            plainTextEdit->appendPlainText("while循环条件不成立，退出循环");
            // 跳过直到endwhile
            int skipPos = currentPos;
            int nested = 1;
            while (skipPos < fullScript.length()) {
                int eol = fullScript.indexOf('\n', skipPos);
                if (eol == -1) eol = fullScript.length();
                QString skipCmd = fullScript.mid(skipPos, eol - skipPos).trimmed();
                skipPos = eol + 1;
                if (skipCmd == "while") nested++;
                else if (skipCmd == "endwhile") nested--;
                if (nested == 0) {
                    currentPos = skipPos;
                    whileBlockStack.pop();
                    break;
                }
            }
        } else {
            plainTextEdit->appendPlainText("while循环条件成立，进入循环体");
        }
        return;
    }

    if (cmdKey == "endwhile") {
        if (whileBlockStack.isEmpty()) {
            plainTextEdit->appendPlainText("错误：endwhile无匹配的while指令！");
            return;
        }

        WhileBlock topBlock = whileBlockStack.top();
        whileBlockStack.pop();

        if (topBlock.isInfinite || topBlock.loopCondition) {
            plainTextEdit->appendPlainText("endwhile：跳转回while指令重新判断条件");
            currentPos = topBlock.startPos;
        } else {
            plainTextEdit->appendPlainText("endwhile：循环条件不成立，退出循环");
        }
        return;
    }

    // ========== 4. FOR指令 ==========
    if (cmdKey == "for") {
        if (cmdParts.size() == 4) {
            QString varName = cmdParts[1];
            bool ok1, ok2;
            int startVal = cmdParts[2].toInt(&ok1);
            int endVal = cmdParts[3].toInt(&ok2);
            if (!ok1 || !ok2) {
                plainTextEdit->appendPlainText("错误：for指令起始/结束值必须为整数");
                return;
            }

            if (!isInLoop) {
                loopStartPos = currentLineStartPos;
                loopCount = startVal;
                loopMaxCount = endVal;
                isInLoop = true;
                isInInfiniteLoop = false;
                scriptVars[varName] = loopCount;
                plainTextEdit->appendPlainText("for循环初始化：" + varName + " = " + QString::number(loopCount));
            }

            if (loopCount > loopMaxCount) {
                plainTextEdit->appendPlainText("for循环执行完毕，退出循环");
                isInLoop = false;
                loopCount = 0;
                loopMaxCount = 0;
                loopStartPos = 0;
                return;
            } else {
                scriptVars[varName] = loopCount;
                plainTextEdit->appendPlainText("for循环当前次数：" + varName + " = " + QString::number(loopCount));
                loopCount++;
                return;
            }
        } else {
            plainTextEdit->appendPlainText("错误：for指令格式无效，正确格式：for 变量名 起始值 结束值");
        }
        return;
    }

    // ========== 5. Modbus核心指令 ==========
    if (lineCmd == "connect") {
        connectToPLC();
        return;
    }

    if (cmdKey == "setip") {
        if (cmdParts.size() == 2) {
            IP = cmdParts[1].trimmed();
            modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter, IP);
            plainTextEdit->appendPlainText("IP已更新为: " + IP);
        } else {
            plainTextEdit->appendPlainText("错误：setip指令格式无效，正确格式：setip 目标IP");
        }
        return;
    }

    if (cmdKey == "read") {
        if (cmdParts.size() == 3) {
            int start = getValue(cmdParts[1]);
            int count = getValue(cmdParts[2]);
            if (start != -1 && count != -1 && start >= 0 && count > 0) {
                readIO(start, count);
            } else {
                plainTextEdit->appendPlainText("错误：read指令参数无效（非变量/非有效整数）");
            }
        } else {
            plainTextEdit->appendPlainText("错误：read指令格式无效，正确格式：read 起始地址 数量");
        }
        return;
    }

    if (cmdKey == "read_to") {
        if (cmdParts.size() == 3) {
            int startAddr = getValue(cmdParts[1]);
            QString varName = cmdParts[2].trimmed();
            if (startAddr == -1 || startAddr < 0 || varName.isEmpty()) {
                plainTextEdit->appendPlainText("错误：read_to指令参数无效（地址≥0，变量名不能为空） - " + lineCmd);
                return;
            }

            if (modbusClient->state() != QModbusDevice::ConnectedState) {
                plainTextEdit->appendPlainText("错误：PLC未连接，无法执行read_to操作");
                return;
            }

            QModbusDataUnit readUnit(QModbusDataUnit::HoldingRegisters, startAddr, 1);
            QModbusReply *reply = modbusClient->sendReadRequest(readUnit, 1);
            if (!reply) {
                plainTextEdit->appendPlainText("错误：read_to请求发送失败：" + modbusClient->errorString());
                return;
            }

            connect(reply, &QModbusReply::finished, this, [this, reply, startAddr, varName]() {
                if (reply->error() != QModbusDevice::NoError) {
                    plainTextEdit->appendPlainText("错误：read_to读取失败：" + reply->errorString() + " - 地址" + QString::number(startAddr));
                } else {
                    const QModbusDataUnit unit = reply->result();
                    if (unit.valueCount() > 0) {
                        int readVal = unit.value(0);
                        scriptVars[varName] = readVal;
                        plainTextEdit->appendPlainText(QString("read_to读取成功：地址%1 值=%2（存入变量%3）")
                                                               .arg(startAddr).arg(readVal).arg(varName));
                    } else {
                        plainTextEdit->appendPlainText("错误：read_to读取结果为空 - 地址" + QString::number(startAddr));
                    }
                }
                reply->deleteLater();
            });
        } else {
            plainTextEdit->appendPlainText("错误：read_to指令格式无效，正确格式：read_to 起始地址 变量名（如 read_to 0 plc_val）");
        }
        return;
    }

    if (cmdKey == "write") {
        if (cmdParts.size() == 3) {
            int start = getValue(cmdParts[1]);
            int value = getValue(cmdParts[2]);
            if (start != -1 && value != -1 && start >= 0) {
                QVector<quint16> values;
                values.append(static_cast<quint16>(value));
                writeIO(start, values);
            } else {
                plainTextEdit->appendPlainText("错误：write指令参数无效（非变量/非有效整数，地址≥0）");
            }
        } else {
            plainTextEdit->appendPlainText("错误：write指令格式无效，正确格式：write 起始地址 数值");
        }
        return;
    }

    if (cmdKey == "write_coil") {
        if (cmdParts.size() == 3) {
            int addr = getValue(cmdParts[1]);
            int val = getValue(cmdParts[2]);
            if (addr != -1 && addr >= 0 && (val == 0 || val == 1)) {
                writeCoil(addr, val == 1);
            } else {
                plainTextEdit->appendPlainText("错误：write_coil指令参数无效（地址≥0，值只能是 0 或 1）");
            }
        } else {
            plainTextEdit->appendPlainText("错误：write_coil指令格式无效，正确格式：write_coil 线圈地址 0/1（如 write_coil 0 1）");
        }
        return;
    }

    // ========== 修复：read_di指令（独立解析） ==========
    if (cmdKey == "read_di") {
        if (cmdParts.size() == 3) {
            int start = getValue(cmdParts[1]);
            bool isCountNumber = false;
            int count = cmdParts[2].toInt(&isCountNumber);

            // 批量读取模式
            if (isCountNumber && start != -1 && count != -1 && start >= 0 && count > 0) {
                readDiscreteInput(start, count);
            }
                // 读取到变量模式
            else {
                QString varName = cmdParts[2].trimmed();
                if (start != -1 && start >= 0 && !varName.isEmpty()) {
                    if (modbusClient->state() != QModbusDevice::ConnectedState) {
                        plainTextEdit->appendPlainText("错误：PLC未连接，无法执行read_di到变量操作");
                        return;
                    }
                    QModbusDataUnit readUnit(QModbusDataUnit::DiscreteInputs, start, 1);
                    QModbusReply *reply = modbusClient->sendReadRequest(readUnit, 1);
                    if (!reply) {
                        plainTextEdit->appendPlainText("错误：read_di到变量请求失败：" + modbusClient->errorString());
                        return;
                    }
                    connect(reply, &QModbusReply::finished, this, [this, reply, start, varName]() {
                        if (reply->error() != QModbusDevice::NoError) {
                            plainTextEdit->appendPlainText("错误：read_di读取失败：" + reply->errorString() + " - 地址" + QString::number(start));
                        } else {
                            const QModbusDataUnit unit = reply->result();
                            if (unit.valueCount() > 0) {
                                int diValue = unit.value(0) != 0 ? 1 : 0;
                                scriptVars[varName] = diValue;
                                plainTextEdit->appendPlainText(QString("read_di读取成功：地址%1 = %2（存入变量%3）")
                                                                       .arg(start).arg(diValue).arg(varName));
                            } else {
                                plainTextEdit->appendPlainText("错误：read_di读取结果为空 - 地址" + QString::number(start));
                            }
                        }
                        reply->deleteLater();
                    });
                } else {
                    plainTextEdit->appendPlainText("错误：read_di指令参数无效（地址需≥0，变量名不能为空）");
                }
            }
        } else {
            plainTextEdit->appendPlainText("错误：read_di指令格式无效，正确格式：\n1. 批量读取：read_di 起始地址 数量\n2. 读取到变量：read_di 起始地址 变量名");
        }
        return;
    }

    // ========== 修复：read_coil指令（独立解析） ==========
    if (cmdKey == "read_coil") {
        if (cmdParts.size() == 3) {
            int start = getValue(cmdParts[1]);
            bool isCountNumber = false;
            int count = cmdParts[2].toInt(&isCountNumber);

            // 批量读取模式
            if (isCountNumber && start != -1 && count != -1 && start >= 0 && count > 0) {
                readCoil(start, count);
            }
                // 读取到变量模式
            else {
                QString varName = cmdParts[2].trimmed();
                if (start != -1 && start >= 0 && !varName.isEmpty()) {
                    if (modbusClient->state() != QModbusDevice::ConnectedState) {
                        plainTextEdit->appendPlainText("错误：PLC未连接，无法执行read_coil到变量操作");
                        return;
                    }
                    QModbusDataUnit readUnit(QModbusDataUnit::Coils, start, 1);
                    QModbusReply *reply = modbusClient->sendReadRequest(readUnit, 1);
                    if (!reply) {
                        plainTextEdit->appendPlainText("错误：read_coil到变量请求失败：" + modbusClient->errorString());
                        return;
                    }
                    connect(reply, &QModbusReply::finished, this, [this, reply, start, varName]() {
                        if (reply->error() != QModbusDevice::NoError) {
                            plainTextEdit->appendPlainText("错误：read_coil读取失败：" + reply->errorString() + " - 地址" + QString::number(start));
                        } else {
                            const QModbusDataUnit unit = reply->result();
                            if (unit.valueCount() > 0) {
                                int coilValue = unit.value(0) != 0 ? 1 : 0;
                                scriptVars[varName] = coilValue;
                                plainTextEdit->appendPlainText(QString("read_coil读取成功：地址%1 = %2（存入变量%3）")
                                                                       .arg(start).arg(coilValue).arg(varName));
                            } else {
                                plainTextEdit->appendPlainText("错误：read_coil读取结果为空 - 地址" + QString::number(start));
                            }
                        }
                        reply->deleteLater();
                    });
                } else {
                    plainTextEdit->appendPlainText("错误：read_coil指令参数无效（地址需≥0，变量名不能为空）");
                }
            }
        } else {
            plainTextEdit->appendPlainText("错误：read_coil指令格式无效，正确格式：\n1. 批量读取：read_coil 起始地址 数量\n2. 读取到变量：read_coil 起始地址 变量名");
        }
        return;
    }

    // ========== 6. 循环跳转逻辑 ==========
    if ((isInLoop || isInInfiniteLoop) && currentPos >= fullScript.length() && loopStartPos > 0) {
        currentPos = loopStartPos;
        plainTextEdit->appendPlainText((isInInfiniteLoop ? "无限循环" : "普通循环") + QString("一轮执行完毕，跳转回循环起始位置"));
        return;
    }

    // ========== 7. 未知指令 ==========
    plainTextEdit->appendPlainText("警告：未知指令，跳过发送 - " + lineCmd);
}

void MainWindow::callAiApiGenerateScript(const QString &aiPrompt)
{
    QString apiKey = "cffa8fe0-262f-4c47-b7b6-29d94af55e73";
    QString apiUrl = "https://ark.cn-beijing.volces.com/api/v3/chat/completions";

    // 修正AI提示词：强制生成endif/endwhile
    QString systemPrompt = R"(
你是一个Qt Modbus脚本生成器，只能生成符合以下指令规范的脚本，每行一条指令，无需额外解释、注释：
1.  连接PLC：connect
2.  设置IP：setip 目标IP（如 setip 127.0.0.1）
3.  读取寄存器：read 起始地址 数量（如 read 0 1）
4.  读取寄存器到变量：read_to 起始地址 变量名（如 read_to 0 val1）
5.  写入寄存器：write 起始地址 数值（如 write 1 10）
6.  延迟：delay 毫秒数（如 delay 1000）
7.  整数赋值：mov 变量名 数值 或 set 变量名 数值（如 mov a 5）
8.  整数算术：add/sub/mul/div/mod 操作数1 操作数2 结果变量（如 add a 3 res）
9.  浮点算术：add_float/sub_float/mul_float/div_float 操作数1 操作数2 结果变量（如 add_float b 2.5 res）
10. 条件判断：if 左值 比较符 右值 → 指令块 → endif（必须配对使用endif结束）
11. 循环：
    - for循环：for 变量名 起始值 结束值 → 指令块 → endfor（必须配对）
    - while条件循环：while 左值 比较符 右值 → 指令块 → endwhile（必须配对）
    - 无限循环：while 1 → 指令块 → endwhile（必须配对使用endwhile结束）
12. 线圈操作：write_coil 地址 0/1（如 write_coil 0 1）、read_coil 地址 变量名（如 read_coil 0 coil0）
13. 离散输入：read_di 地址 变量名（如 read_di 0 di0）
禁止生成任何不符合上述规范的内容，直接返回脚本内容即可，无其他文字说明。
)";

    QJsonObject requestJson;
    requestJson["model"] = "doubao-seed-1-8-251228";
    QJsonArray messages;

    QJsonObject systemMsg;
    systemMsg["role"] = "system";
    systemMsg["content"] = systemPrompt;
    messages.append(systemMsg);

    QJsonObject userMsg;
    userMsg["role"] = "user";
    userMsg["content"] = aiPrompt;
    messages.append(userMsg);

    requestJson["messages"] = messages;
    requestJson["temperature"] = 0.2;
    requestJson["max_tokens"] = 1000;

    QJsonDocument doc(requestJson);
    QByteArray postData = doc.toJson(QJsonDocument::Compact);

    QNetworkRequest request;
    request.setUrl(QUrl(apiUrl));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());

    QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone);
    request.setSslConfiguration(sslConfig);

    QNetworkReply *reply = networkManager->post(request, postData);
    plainTextEdit->appendPlainText("=== 正在调用AI API生成脚本，需求：" + aiPrompt + " ===");

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            QString errorMsg = "AI API调用失败：" + reply->errorString();
            plainTextEdit->appendPlainText(errorMsg);
            reply->deleteLater();
            return;
        }

        QByteArray responseData = reply->readAll();
        reply->deleteLater();

        QJsonDocument responseDoc = QJsonDocument::fromJson(responseData);
        if (!responseDoc.isObject()) {
            plainTextEdit->appendPlainText("=== AI响应解析失败：非JSON格式 ===");
            return;
        }

        QJsonObject responseObj = responseDoc.object();
        if (responseObj.contains("error")) {
            QString errorMsg = "AI API返回错误：" + responseObj["error"].toObject()["message"].toString();
            plainTextEdit->appendPlainText(errorMsg);
            return;
        }

        QJsonArray choices = responseObj["choices"].toArray();
        if (choices.isEmpty()) {
            plainTextEdit->appendPlainText("=== AI未生成有效脚本 ===");
            return;
        }

        QJsonObject choiceObj = choices.first().toObject();
        QJsonObject messageObj = choiceObj["message"].toObject();
        QString aiScript = messageObj["content"].toString().trimmed();

        if (aiScript.isEmpty()) {
            plainTextEdit->appendPlainText("=== AI生成的脚本为空 ===");
            return;
        }

        plainTextEdit->appendPlainText("=== AI脚本生成成功，内容如下： ===\n" + aiScript);
        ui->text->setPlainText(aiScript);
        fullScript = aiScript;
        currentPos = 0;

        if (execTimer->isActive()) {
            execTimer->stop();
        }

        // 重置所有状态（包括新栈）
        scriptVars.clear();
        scriptFloatVars.clear();
        isInLoop = false;
        loopCount = 0;
        loopMaxCount = 0;
        loopStartPos = 0;
        ifConditionResult = true;
        isInDelay = false;
        remainingDelayMs = 0;
        isInInfiniteLoop = false;
        ifBlockStack.clear();
        whileBlockStack.clear();
        ifNestedCount = 0;
        whileNestedCount = 0;

        execTimer->start();
        plainTextEdit->appendPlainText("=== AI脚本已自动启动执行 ===");
    });
}


void MainWindow::writeCoil(int coilAddress, bool value)
{
    // 在界面上显示正在尝试写入的线圈地址和值
    plainTextEdit->appendPlainText("尝试写入线圈地址 " + QString::number(coilAddress) + " 的值: " + (value ? "1" : "0"));

    // 检查Modbus设备连接状态，如果未连接则返回
    if (modbusClient->state() != QModbusDevice::ConnectedState) {
        plainTextEdit->appendPlainText("PLC未连接，当前状态: " + QString::number(modbusClient->state()));
        return;
    }

    // 创建Modbus数据单元，指定为线圈类型，设置起始地址和数量
    // 线圈（Coils）对应 Modbus 功能码 05（单线圈写入）
    QModbusDataUnit writeUnit(QModbusDataUnit::Coils, coilAddress, 1);
    writeUnit.setValue(0, value ? 0xFF00 : 0x0000); // 线圈值：1 对应 0xFF00，0 对应 0x0000

    QModbusReply *reply = modbusClient->sendWriteRequest(writeUnit, 1); // 注意从站地址
    if (!reply) {
        plainTextEdit->appendPlainText("写入线圈请求失败: " + modbusClient->errorString());
        return;
    }

    connect(reply, &QModbusReply::finished, this, [this, reply, coilAddress, value]() {
        if (reply->error() != QModbusDevice::NoError) {
            plainTextEdit->appendPlainText("写入线圈失败: " + reply->errorString());
        } else {
            plainTextEdit->appendPlainText("写入线圈成功：地址 " + QString::number(coilAddress) + " = " + (value ? "1" : "0"));
        }
        reply->deleteLater();
    });
}

void MainWindow::readDiscreteInput(int startAddress, int quantity)
{
    plainTextEdit->appendPlainText("尝试读取离散输入地址 " + QString::number(startAddress) +
                                   " 的 " + QString::number(quantity) + " 个点位");

    if (!modbusClient || modbusClient->state() != QModbusDevice::ConnectedState) {
        plainTextEdit->appendPlainText("错误：PLC未连接，无法读取离散输入！");
        return;
    }

    // 离散输入（Discrete Inputs）对应Modbus功能码02
    QModbusDataUnit readUnit(QModbusDataUnit::DiscreteInputs, startAddress, quantity);
    QModbusReply *reply = modbusClient->sendReadRequest(readUnit, 1); // 从站地址需匹配PLC

    if (!reply) {
        plainTextEdit->appendPlainText("读取离散输入请求失败: " + modbusClient->errorString());
        return;
    }

    connect(reply, &QModbusReply::finished, this, [this, reply, startAddress]() {
        if (reply->error() != QModbusDevice::NoError) {
            plainTextEdit->appendPlainText("读取离散输入失败: " + reply->errorString());
        } else {
            const QModbusDataUnit unit = reply->result();
            for (uint i = 0; i < unit.valueCount(); i++) {
                int addr = startAddress + i;
                // 离散输入值：0=关闭，非0=开启（通常用1表示）
                int value = unit.value(i) != 0 ? 1 : 0;
                plainTextEdit->appendPlainText(QString("离散输入 %1 值: %2（%3）")
                                                       .arg(addr).arg(value).arg(value ? "开启" : "关闭"));
            }
        }
        reply->deleteLater();
    });
}

// 读取线圈（对应AB PLC物理输出点，可读可写）
void MainWindow::readCoil(int startAddress, int quantity)
{
    plainTextEdit->appendPlainText("尝试读取线圈地址 " + QString::number(startAddress) +
                                   " 的 " + QString::number(quantity) + " 个点位");

    if (!modbusClient || modbusClient->state() != QModbusDevice::ConnectedState) {
        plainTextEdit->appendPlainText("错误：PLC未连接，无法读取线圈！");
        return;
    }

    // 线圈（Coils）对应Modbus功能码01
    QModbusDataUnit readUnit(QModbusDataUnit::Coils, startAddress, quantity);
    QModbusReply *reply = modbusClient->sendReadRequest(readUnit, 1);

    if (!reply) {
        plainTextEdit->appendPlainText("读取线圈请求失败: " + modbusClient->errorString());
        return;
    }

    connect(reply, &QModbusReply::finished, this, [this, reply, startAddress]() {
        if (reply->error() != QModbusDevice::NoError) {
            plainTextEdit->appendPlainText("读取线圈失败: " + reply->errorString());
        } else {
            const QModbusDataUnit unit = reply->result();
            for (uint i = 0; i < unit.valueCount(); i++) {
                int addr = startAddress + i;
                int value = unit.value(i) != 0 ? 1 : 0;
                plainTextEdit->appendPlainText(QString("线圈 %1 值: %2（%3）")
                                                       .arg(addr).arg(value).arg(value ? "开启" : "关闭"));
            }
        }
        reply->deleteLater();
    });
}
