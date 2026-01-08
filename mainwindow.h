#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPlainTextEdit>
#include <QModbusTcpClient>  // 用于Modbus TCP客户端
#include <QTime>
#include <QString>
#include <QTimer>            // 已使用，明确引入
#include <QVector>           // 用于Modbus写入操作
#include <QNetworkAccessManager> // 新增：AI API网络请求所需
#include <QNetworkReply>     // 新增：AI API响应处理所需
#include <QJsonObject>       // 新增：AI API JSON解析所需
#include <QJsonDocument>     // 新增：AI API JSON解析所需
#include <QStack>            // 新增：用于if/while块的栈结构
#include <QPair>             // 新增：辅助解析操作数

QT_BEGIN_NAMESPACE
namespace Ui {
    class MainWindow;
}
QT_END_NAMESPACE

// 新增：if块结构体（管理if条件和范围）
struct IfBlock {
    int startPos;          // if指令所在行的起始位置
    bool conditionResult;  // if条件判断结果
    int nestedLevel;       // 嵌套层级（处理多if嵌套）
};

// 新增：while块结构体（管理while循环和范围）
struct WhileBlock {
    int startPos;          // while指令所在行的起始位置
    bool isInfinite;       // 是否是无限循环（while 1）
    bool loopCondition;    // 循环条件结果（仅条件while有效）
    int nestedLevel;       // 嵌套层级
};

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
    // 新增：AI脚本生成执行相关（若需手动关联槽函数，可在此声明；当前指令触发无需额外槽函数，仅需核心API调用函数）
    void callAiApiGenerateScript(const QString &aiPrompt); // 新增：AI API调用核心函数声明
    void writeCoil(int coilAddress, bool value);
    void readDiscreteInput(int startAddress, int quantity);
    void readCoil(int startAddress, int quantity);
private:
    QModbusTcpClient *modbusClient;
    Ui::MainWindow *ui;
    QString TEXT;
    QPlainTextEdit* plainTextEdit;
    QString fullScript; // 存储脚本的所有行
    int currentPos = 0;     // 当前执行的行号
    QTimer *execTimer;    // 驱动逐行执行的定时器
    QMap<QString, int> scriptVars; // 存储脚本变量（键：变量名，值：变量值）
    // 循环/条件辅助状态
    int loopStartPos; // 循环起始位置（用于while/for循环）
    int loopCount;    // 循环计数器（用于for循环）
    int loopMaxCount; // 循环最大次数（用于for循环）
    bool isInLoop;    // 是否处于循环中
    bool ifConditionResult; // if条件判断结果
    bool isInDelay;       // 是否处于延迟状态
    int remainingDelayMs; // 延迟剩余时间（毫秒）
    QMap<QString, int> scriptIntVars;       // 整数变量
    QMap<QString, double> scriptFloatVars;  // 浮点变量
    bool isInInfiniteLoop;  // 新增：while 1 无限循环标记
    QNetworkAccessManager *networkManager; // 新增：AI API网络请求管理器（关键补充）

    // ========== 新增：endif/endwhile 所需核心变量 ==========
    QStack<IfBlock> ifBlockStack;       // if块栈（支持嵌套）
    QStack<WhileBlock> whileBlockStack; // while块栈（支持嵌套）
    int ifNestedCount = 0;              // if嵌套计数器
    int whileNestedCount = 0;           // while嵌套计数器
};

#endif // MAINWINDOW_H