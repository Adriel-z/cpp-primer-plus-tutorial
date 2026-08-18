/*
 * ============================================================
 * 01_标准输入输出.cpp —— cin 提取、失败恢复、cout 格式化、
 *                       cerr/clog 差异、缓冲区与 flush
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 17 章《输入、输出和文件》
 * 学习目标：
 *   1. 理解 cin >> 按"空白分隔"提取，以及提取失败（failbit）的产生与恢复
 *      （clear() + ignore()，真实场景：用户/外部数据输错后程序不能崩）
 *   2. 掌握 cout 格式化：setw/setfill/setprecision/fixed/hex/oct
 *      （宽度只对下一个输出生效、精度持续生效——两个经典陷阱）
 *   3. 分清 cerr 与 clog：无缓冲 vs 缓冲，以及 stdout/stderr 重定向差异
 *   4. 理解缓冲区与 endl vs '\n'：flush 时机决定"数据何时真正落盘"
 * 编译运行（两个模式）：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 01_标准输入输出.cpp -o /tmp/01_标准输入输出.bin
 *   /tmp/01_标准输入输出.bin            # 正常模式（clog 正常退出时刷新）
 *   /tmp/01_标准输入输出.bin crash      # 崩溃模式（_Exit 模拟异常终止）
 *   重定向对比：./bin >/tmp/o.txt 2>/tmp/e.txt  —— 见文件末尾"运行结果与解析"
 * ============================================================
 */
#include <iostream>   // cout / cin / cerr / clog：四个标准流对象都在这
#include <sstream>    // istringstream：把字符串当输入流，用来"注入"测试数据
#include <iomanip>    // setw / setfill / setprecision / hex / oct / fixed 等操纵符
#include <fstream>    // ofstream：写文件（缓冲演示要用）
#include <string>     // std::string / std::getline
#include <limits>     // numeric_limits<streamsize>::max()：ignore 要跳过的最大长度
#include <chrono>     // steady_clock：计时用（endl vs '\n' 性能实测）
#include <filesystem> // file_size：查看文件实际落盘了多少字节
#include <algorithm>   // std::min：计时取 3 次最小值用
#include <cstdlib>    // std::_Exit：不运行析构、不刷新缓冲地终止进程

int main(int argc, char* argv[]) {
    // 关闭与 C 库 stdio 的同步。两个作用：
    // ① 性能：cout 不再每字符同步到 stdout（实测差异可达数倍，见演示 6 的注释）；
    // ② 让 clog 恢复"有缓冲"的本性——默认同步开启时，cerr/clog 都直接映射到
    //    C 库的 stderr，而 glibc 的 stderr 恒为无缓冲，clog 就退化成和 cerr 一样了。
    //    关闭同步后 clog 才真正使用自己的缓冲区（后面演示 4 会证明这一点）。
    std::ios::sync_with_stdio(false);

    // ============ 演示 1：cin >> 按空白分隔提取 ============
    // 真实场景：cin 从键盘读，istringstream 从字符串读——提取规则完全一样。
    // 教学要求程序无交互，所以用 istringstream 注入数据（等效于用户敲了这些内容）。
    std::cout << "===== 演示 1：>> 的空白分隔 =====" << std::endl;
    std::istringstream words("  苹果  香蕉 橙子");  // 前导空格 + 中间多个空格
    std::string w;
    std::string joined;                  // 把 token 拼起来一次打印，避免行尾多余空格
    // >> 的行为：① 跳过前导空白；② 读到下一个空白为止；③ 返回流对象本身，
    // 可隐式转 bool（= !fail()），所以 while (stream >> x) 是"读到失败为止"的标准写法。
    while (words >> w) {
        joined += "[" + w + "] ";        // 中括号便于看清每个词
    }
    if (!joined.empty()) joined.pop_back();   // 去掉最后一个 token 后的空格
    std::cout << joined << "\n>> 自动跳过所有空白（空格、制表符、换行），遇到空白就停。\n\n";

    // 一次写多个 >>：按顺序逐个提取，数字与数字之间靠空白分隔
    std::istringstream two("12 34");
    int a = 0, b = 0;
    two >> a >> b;                       // 等价于 two >> a; 再 two >> b;
    std::cout << "一行两个数 12 34  →  a=" << a << "  b=" << b << "\n\n";

    // 数字提取在"非数字字符"处停止：读 "12abc" 得到 12，剩下的 "abc" 留在流里
    // （真实场景：外部数据格式不干净时，这个特性决定了解析的落点）
    std::istringstream mixed("12abc");
    int n = 0;
    mixed >> n;                          // 读到 12 就停，'a' 不是数字的一部分
    std::string rest;
    mixed >> rest;                       // 流的剩余部分 "abc" 可以被继续读走
    std::cout << "读 \"12abc\"：数字部分 n=" << n << "，剩余留在流里：\"" << rest << "\"\n\n";

    // ============ 演示 2：类型检查失败 → 进入失败状态 → clear()+ignore() 恢复 ============
    // 真实场景：用户输错、外部文件/接口数据不符合预期——程序必须识别并恢复，不能静默继续。
    std::cout << "===== 演示 2：提取失败与恢复（clear + ignore）=====" << std::endl;
    // 模拟三行用户输入：第一行正常，第二行第一个字段不是数字，第三行正常
    std::istringstream input("42 100\n不是数字 7\n88 99\n");
    int x = 0, y = 0;
    int row = 0;                         // 记录正在解析第几行

    // 第 1 行：正常
    ++row;
    input >> x >> y;
    std::cout << "第 " << row << " 行：x=" << x << " y=" << y << "  ✓\n";

    // 第 2 行：第一个 token "不是数字" 不是 int，提取失败！
    ++row;
    input >> x >> y;
    if (input.fail()) {                  // fail() 为真 = failbit（或 badbit）已置位
        // 关键事实（C++11 起）：提取失败时，目标变量被置为 0 而不是保持旧值，
        // 所以"不检查就直接用"会拿到 0 —— 这正是必须检查返回值的原因。
        std::cout << "第 " << row << " 行：提取失败！fail()=" << input.fail()
                  << "  x 已被置 0，y 未提取（保持 " << y << "）\n";
        // 恢复第一步：clear() 清除 failbit/eofbit，让流恢复可用
        input.clear();
        // 恢复第二步：ignore(最多跳过的字符数, 停止字符) —— 把当前行剩余内容
        // （含行尾换行）全部丢弃。真实交互场景中这就是"提示用户重新输入这一行"。
        // numeric_limits<streamsize>::max() 表示"不限量跳过，直到遇到 '\n' 或 EOF"。
        input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "     clear() 清掉状态位，ignore() 丢弃坏行，继续读下一行\n";
    }

    // 第 3 行：恢复成功后正常解析
    ++row;
    input >> x >> y;
    std::cout << "第 " << row << " 行：x=" << x << " y=" << y << "  ✓（坏行已跳过）\n\n";

    // ============ 演示 3：cout 格式化 ============
    std::cout << "===== 演示 3：setw / setfill / setprecision / hex / oct =====" << std::endl;
    int v = 42;
    double pi = 3.14159265358979;        // π 的 14 位小数，用来展示精度控制

    // setw(8) = 最小宽度 8，默认右对齐，不足补空格
    std::cout << "|" << std::setw(8) << v << "|  ← setw(8) 右对齐\n";
    // setfill('*') 改变填充字符；left 改为左对齐
    std::cout << "|" << std::setw(8) << std::setfill('*') << std::left << v << "|  ← 左对齐+填充*\n";
    // 用完恢复：填充符改回空格、对齐改回右对齐（格式化状态是持久的，用完必须复位）
    std::cout << std::setfill(' ') << std::right;
    // 经典陷阱①：setw 只对"下一个"输出生效，第二个输出又变回默认宽度
    std::cout << "|" << std::setw(8) << "a" << "b" << "|  ← setw 只对紧跟着的一个输出生效\n";

    // 默认精度：6 位"有效数字"（不是小数点后 6 位！）
    std::cout << "默认：  " << pi << "  ← 默认 6 位有效数字\n";
    // setprecision(3) 在默认浮点模式下 = 3 位有效数字 → 3.14
    std::cout << "setprecision(3)： " << std::setprecision(3) << pi << "  ← 3 位有效数字\n";
    // fixed + setprecision(3) = 固定小数点，3 位"小数位" → 3.142
    std::cout << "fixed+setprecision(3)：" << std::fixed << std::setprecision(3)
              << pi << "  ← fixed 后是小数位数\n";
    // 经典陷阱②：setprecision/fixed 是"持久"的（与 setw 相反），后面所有浮点输出都受影响
    // 复位回默认：fixed 关掉、精度回 6 位有效数字
    std::cout << std::defaultfloat << std::setprecision(6);

    // 进制：dec/hex/oct 也是持久的流状态
    std::cout << "255 = " << std::dec << 255
              << "（十进制） = " << std::hex << 255
              << "（十六进制） = " << std::oct << 255 << "（八进制）\n";
    // showbase：给 0x / 0 前缀，一眼看出进制；uppercase 让字母大写
    std::cout << std::showbase << std::hex << 255 << "  " << std::oct << 255
              << std::noshowbase << std::dec << "  ← showbase 前缀\n";
    std::cout << std::hex << std::uppercase << 255 << std::nouppercase << std::dec
              << "  ← uppercase\n\n";

    // ============ 演示 4：cerr 与 clog（配合 shell 重定向看差异）============
    // 约定：cout→标准输出(1)，cerr/clog→标准错误(2)。
    // 重定向时 `> out.txt` 只接住 cout；`2> err.txt` 才接住 cerr/clog。
    // 本程序需要重定向运行才能看到差异，见文件末尾的"运行结果与解析"。
    std::cout << "===== 演示 4：cerr 与 clog（请重定向 2>err.txt 观察）=====" << std::endl;
    std::cerr << "[cerr] 错误流：无缓冲，每条输出立即写出\n";
    std::clog << "[clog] 日志流：有缓冲，先攒在缓冲区里\n";
    std::cerr << "[cerr] 提示：正常退出时 clog 会由析构函数自动刷新，内容不丢；\n";
    std::cerr << "[cerr]       但进程被 kill -9 / 崩溃时，clog 缓冲内容会丢失——\n";
    std::cerr << "[cerr]       这正是生产日志「丢日志」事故的根源之一。\n\n";

    // ============ 演示 5：缓冲区与 flush 时机（用文件大小说话）============
    // 真实场景：写日志/写数据库导出文件时，"数据还没落盘"会导致宕机丢数据。
    std::cout << "===== 演示 5：flush 时机（file_size 反映「真正落盘」的字节数）=====" << std::endl;
    const char* demoFile = "/tmp/17_缓冲演示.txt";
    {
        std::ofstream f(demoFile);       // 打开即截断（默认 trunc 模式）
        f << "第一行\n";                 // 写入 10 字节（"第一行"=9 字节 UTF-8 + '\n'）
        // 关键现象：此时数据还在 ofstream 的缓冲区（约 8KB）里，还没交给操作系统！
        std::cout << "写入后、未 flush：file_size=" << std::filesystem::file_size(demoFile)
                  << "  ← 缓冲区还没落盘\n";
        f.flush();                       // flush 把缓冲区内容真正写入文件
        std::cout << "flush() 之后：    file_size=" << std::filesystem::file_size(demoFile)
                  << "  ← 10 字节落盘\n";
        f << "第二行" << std::endl;      // endl = '\n' + flush，等价于写一行再冲刷
        std::cout << "endl 之后：        file_size=" << std::filesystem::file_size(demoFile)
                  << "  ← 又 10 字节落盘\n";
    }                                    // 离开作用域，析构函数自动 close + flush
    {
        std::ifstream f(demoFile);       // 读回文件，证明内容完整
        std::string line, joined;
        while (std::getline(f, line)) joined += "[" + line + "] ";
        if (!joined.empty()) joined.pop_back();   // 去掉行尾空格，输出与文件内容逐字一致
        std::cout << "文件最终内容：" << joined << "\n\n";
    }

    // ============ 演示 6：endl vs '\n' 的真实性能差（本机实测数据）============
    // 真实场景：日志系统每秒写几万行，若每行都 endl（=每次 flush），
    // 每次 flush 都是一次系统调用，吞吐量会被拖垮。业界做法：'\n' + 定期 flush。
    std::cout << "===== 演示 6：endl vs '\\n' 性能（写 100 万行到 /dev/null）=====" << std::endl;
    const int LINES = 1000000;           // 100 万行，模拟高吞吐日志
    // 基准测试惯例：每项测 3 次取最小值，减小调度/缓存噪声（单次测量波动很大）
    auto ms = [](auto a, auto b) {       // 小工具函数：算两个时刻的毫秒差
        return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
    };
    long long tNewline = 1LL << 60, tEndl = 1LL << 60;   // 初始化为"极大值"，取 min
    for (int rep = 0; rep < 3; ++rep) {
        auto t0 = std::chrono::steady_clock::now();
        {
            std::ofstream f("/dev/null"); // 黑洞设备：只测写开销，不占磁盘
            for (int i = 0; i < LINES; ++i) f << "日志行 " << i << " 的内容\n";
        }                                 // 只用 '\n'：缓冲区满才自动 flush
        auto t1 = std::chrono::steady_clock::now();
        {
            std::ofstream f("/dev/null");
            for (int i = 0; i < LINES; ++i) f << "日志行 " << i << " 的内容" << std::endl;
        }                                 // 每行 endl：每行一次 flush 系统调用
        auto t2 = std::chrono::steady_clock::now();
        tNewline = std::min(tNewline, static_cast<long long>(ms(t0, t1)));      // 3 次取最小
        tEndl = std::min(tEndl, static_cast<long long>(ms(t1, t2)));
    }
    std::cout << "100 万行用 '\\n'  ：" << tNewline << " ms（3 次取最小）\n";
    std::cout << "100 万行用 endl ：" << tEndl << " ms（3 次取最小）\n";
    std::cout << "endl 慢 " << (double)tEndl / tNewline << " 倍"
              << "（endl=每行 flush，把数据从用户态缓冲区一次一次搬到内核）\n\n";

    // ============ 演示 7：异常终止时的缓冲丢失（crash 模式）============
    // 真实场景：服务器被 kill -9、程序段错误崩溃——未 flush 的日志/数据全部蒸发。
    // 用 argv[1]=="crash" 模拟"进程异常终止"，对比正常退出，看 clog 的缓冲差异。
    if (argc > 1 && std::string(argv[1]) == "crash") {
        std::cout << std::flush;         // 先把 cout 冲刷掉，避免演示 1~6 的输出也一起丢失
        std::cerr << "[crash] 现在调用 _Exit(0)：不运行析构函数、不刷新任何缓冲\n";
        std::cerr << "[crash] cerr 无缓冲，这行一定存活；下面 clog 那行会丢失：\n";
        std::clog << "[clog] 我还在缓冲区里，_Exit 不救我，我要消失了\n";
        std::_Exit(0);                   // 模拟崩溃：直接终止，跳过所有析构（不 flush）
    }

    std::cerr << "[cerr] 正常退出：clog 由析构自动刷新，[clog] 那行不会丢\n";
    std::cout << "程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译：g++ -std=c++17 -Wall -Wextra -pedantic 01_标准输入输出.cpp -o /tmp/01_标准输入输出.bin
   零警告通过。运行分两种模式，并做标准输出/标准错误分离重定向：
   /tmp/01_标准输入输出.bin          > /tmp/01_normal_out.txt 2> /tmp/01_normal_err.txt
   /tmp/01_标准输入输出.bin crash    > /tmp/01_crash_out.txt  2> /tmp/01_crash_err.txt

   【正常模式 stdout（/tmp/01_normal_out.txt，原样粘贴）】
   ===== 演示 1：>> 的空白分隔 =====
   [苹果] [香蕉] [橙子]
   >> 自动跳过所有空白（空格、制表符、换行），遇到空白就停。

   一行两个数 12 34  →  a=12  b=34

   读 "12abc"：数字部分 n=12，剩余留在流里："abc"

   ===== 演示 2：提取失败与恢复（clear + ignore）=====
   第 1 行：x=42 y=100  ✓
   第 2 行：提取失败！fail()=1  x 已被置 0，y 未提取（保持 100）
        clear() 清掉状态位，ignore() 丢弃坏行，继续读下一行
   第 3 行：x=88 y=99  ✓（坏行已跳过）

   ===== 演示 3：setw / setfill / setprecision / hex / oct =====
   |      42|  ← setw(8) 右对齐
   |42******|  ← 左对齐+填充*
   |       ab|  ← setw 只对紧跟着的一个输出生效
   默认：  3.14159  ← 默认 6 位有效数字
   setprecision(3)： 3.14  ← 3 位有效数字
   fixed+setprecision(3)：3.142  ← fixed 后是小数位数
   255 = 255（十进制） = ff（十六进制） = 377（八进制）
   0xff  0377  ← showbase 前缀
   FF  ← uppercase

   ===== 演示 4：cerr 与 clog（请重定向 2>err.txt 观察）=====
   ===== 演示 5：flush 时机（file_size 反映「真正落盘」的字节数）=====
   写入后、未 flush：file_size=0  ← 缓冲区还没落盘
   flush() 之后：    file_size=10  ← 10 字节落盘
   endl 之后：        file_size=20  ← 又 10 字节落盘
   文件最终内容：[第一行] [第二行]

   ===== 演示 6：endl vs '\n' 性能（写 100 万行到 /dev/null）=====
   100 万行用 '\n'  ：81 ms（3 次取最小）
   100 万行用 endl ：793 ms（3 次取最小）
   endl 慢 9.79012 倍（endl=每行 flush，把数据从用户态缓冲区一次一次搬到内核）

   程序正常结束。

   【正常模式 stderr（/tmp/01_normal_err.txt，原样粘贴）】
   [cerr] 错误流：无缓冲，每条输出立即写出
   [clog] 日志流：有缓冲，先攒在缓冲区里
   [cerr] 提示：正常退出时 clog 会由析构函数自动刷新，内容不丢；
   [cerr]       但进程被 kill -9 / 崩溃时，clog 缓冲内容会丢失——
   [cerr]       这正是生产日志「丢日志」事故的根源之一。

   [cerr] 正常退出：clog 由析构自动刷新，[clog] 那行不会丢

   【crash 模式 stderr（/tmp/01_crash_err.txt，原样粘贴）】
   [cerr] 错误流：无缓冲，每条输出立即写出
   [clog] 日志流：有缓冲，先攒在缓冲区里
   [cerr] 提示：正常退出时 clog 会由析构函数自动刷新，内容不丢；
   [cerr]       但进程被 kill -9 / 崩溃时，clog 缓冲内容会丢失——
   [cerr]       这正是生产日志「丢日志」事故的根源之一。

   [crash] 现在调用 _Exit(0)：不运行析构函数、不刷新任何缓冲
   [crash] cerr 无缓冲，这行一定存活；下面 clog 那行会丢失：
   （对比：crash 模式的 stdout 与正常模式在演示 1~6 完全一致，但没有
    "程序正常结束。"——程序在 _Exit 处直接终止了。）

   逐行解析（结合知识点）：
   - 演示 1 的 "[苹果] [香蕉] [橙子]"：输入串开头有两个空格，>> 自动跳过；
     每个词之间哪怕有多个空格也只切出一个 token——这就是"空白分隔"。
     "读 12abc"：>> 读数字时在第一个非数字字符 'a' 处停下，n=12，"abc" 留在
     流里可被继续读走。真实场景：解析 "2026-08-17" 这种日期字符串时，
     用 >> 读年份后，"-08-17" 还留在流里，需要 getline 或再次 >> 处理。
   - 演示 2 是本章最重要的实战模式：第 2 行首字段 "不是数字"，提取失败后
     fail()=1；x 被置 0（C++11 起标准规定失败时把目标置 0，而不是保留旧值，
     所以不检查就使用必然拿到 0——错误被静默吞掉）；y 因为链式 >> 遇到
     failbit 后 sentry 直接失败，根本没执行提取，保持上一行的 100。
     clear() 清掉状态位 + ignore(max,'\n') 丢弃整行坏数据，第 3 行 "88 99"
     正常解析。这就是"程序不能因为用户输错而崩溃"的标准恢复套路。
   - 演示 3："|      42|" 说明 setw(8) 默认右对齐补空格；setfill('*')+left
     变成 "|42******|"。"|       ab|" 印证经典陷阱①：setw 只对紧跟着的一个
     输出生效，'b' 就贴在了 'a' 后面。"默认 3.14159"=6 位有效数字；
     setprecision(3) 是 3 位有效数字 → 3.14；fixed 之后才是 3 位小数位 → 3.142。
     陷阱②：setprecision/fixed/hex 都是持久状态，用完必须复位（代码里已复位）。
     "255 = ff = 377" 是同一数值在不同进制的表示；showbase 加 0x/0 前缀；
     uppercase 让字母变大写 FF。
   - 演示 4+正常模式 stderr：cerr 与 clog 都进了 err.txt 而没进 out.txt——
     说明它们走标准错误（文件描述符 2），重定向必须用 2> 才能接到。
     [clog] 那行在正常退出时出现 = 析构函数自动 flush，内容不丢。
   - 演示 5 用文件大小"看见"缓冲区：写入 10 字节后 file_size=0（数据还在
     ofstream 约 8KB 的缓冲区里，没交给操作系统）；flush() 后变 10；endl
     等价于 '\n'+flush，又 10。最终文件内容完整。真实含义：进程崩溃/断电时，
     没 flush 的数据可能根本没落盘。
   - 演示 6 是本机实测（g++ 15.2 / Ubuntu 26.04）：100 万行 '\n' 81ms vs
     endl 793ms，慢约 9.8 倍（每项测 3 次取最小值——基准测试惯例，单次测量
     受调度噪声影响大；多次运行 min-of-3 在 80~90ms vs 790~820ms 之间波动），
     但"endl 慢近一个数量级"是稳定结论——endl 每行触发一次 flush() 系统调用，
     '\n' 只在缓冲区满时（约 8KB）才落盘。生产日志库（如 spdlog）写文件
     都用 '\n' + 定期/定量 flush，而不是 endl。
   - 演示 7 crash 模式 stderr 对比：最后一行 "[clog] 我还在缓冲区里..."
     消失了——_Exit 不运行析构、不刷新缓冲，clog 攒的数据被丢弃。
     注意第一条 [clog] 却存活了：libstdc++ 中 cerr 与 clog 共享同一个底层
     缓冲区（都指向 fd 2），cerr 带 unitbuf 标志，之后每条 [cerr] 写入都会
     冲刷共享缓冲区，把 [clog] 的数据连带冲走；而最后一条 [clog] 写完后
     没有任何后续写出，_Exit 一到就没了（本机实测：仅 clog 写入+_Exit 时
     内容全部丢失；clog 后跟一条 cerr 时两者都存活）。这就是教科书没讲的
     实现细节，也是"进程被 kill -9 时缓冲日志丢失"的真实事故机理。 */
