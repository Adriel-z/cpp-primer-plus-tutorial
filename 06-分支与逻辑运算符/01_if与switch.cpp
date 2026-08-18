/*
 * ============================================================
 *  文件名：01_if与switch.cpp
 *  知识点：分支语句——if-else 链的悬空 else、switch 的
 *          fallthrough 与 [[fallthrough]]、跳转表优化与限制、
 *          C++17 的 if 初始化语句
 *  学习目标：
 *    1. 识破"悬空 else"陷阱：else 绑定"最近的未配对 if"，与缩进无关
 *    2. 掌握 switch 的 fallthrough 语义：空 case 堆叠合法；
 *       有语句的贯穿必须用 C++17 [[fallthrough]] 显式声明
 *    3. 理解跳转表优化：密集连续 case 实测为"一次索引访存"（O(1)），
 *       并知道 case 为什么必须是整型常量表达式
 *    4. 用 switch 实现真实场景：菜单 / 状态机 / HTTP 错误码分发
 *    5. 用 C++17 的 if 初始化语句把临时变量作用域缩到最小
 *  编译运行（-Wall 自带 -Wimplicit-fallthrough，所以所有"有意贯穿"
 *  都必须写 [[fallthrough]] 才能零警告）：
 *    g++ -std=c++17 -Wall -Wextra -pedantic 01_if与switch.cpp -o /tmp/01_if与switch.bin
 *    /tmp/01_if与switch.bin
 *  ⚠ 唯一保留的警告（教学需要，规格书允许）：
 *    编译会报一条 -Wdangling-else 警告，指向 [1] 的嵌套 if——
 *    这条警告本身就是"悬空 else"演示的一部分：编译器在提醒
 *    "这里的 else 可能有歧义"。它证明编译器也会警惕这个陷阱，
 *    正式代码里出现它意味着必须加花括号。
 * ============================================================
 */
#include <iostream>
#include <sstream>     // std::istringstream：把预置字符串当输入流，规避交互输入
#include <string>
#include <unordered_map>

using std::cout;
using std::endl;
using std::string;

/* ---------- 1. 悬空 else（dangling else）陷阱 ---------- */
static void demo_dangling_else() {
    cout << "===== [1] 悬空 else：else 绑定最近的未配对 if =====" << endl;

    const bool a = true;    // 外层条件为真
    const bool b = false;   // 内层条件为假

    // 下面的缩进暗示："else" 属于外层 if(a)（else 与 if 对齐）。
    // 但 C++ 语法规则是：else 与"最近的、尚未配对的 if"结合，
    // 编译器忽略缩进、空行、注释，只按语法结构配对。
    // 所以这里的 else 实际绑定的是内层 if(b)，外层 if(a) 没有自己的 else。
    if (a)
        if (b)
            cout << "  [陷阱] a 为真且 b 为真" << endl;
    else                                     // ← 缩进与 if(a) 对齐，误导读者
        cout << "  [陷阱] 实际绑定内层 if(b)：b 为假 → 打印这行" << endl;

    // 输出印证：a=true, b=false 时，若 else 真属于外层，则什么都不该打印
    // （外层 if 为真走真分支，真分支内 b 为假又什么都不做）；
    // 实际却打印了 else 分支 → 证明 else 被内层 if(b) 抢走了。
    // 正确做法：永远用花括号明确嵌套层级，让绑定关系一目了然：
    if (a) {
        if (b) {
            cout << "  [修复] a 且 b 均为真" << endl;
        }                                    // 内层 if 到此结束
    } else {                                 // 这个 else 才真正属于外层 if(a)
        cout << "  [修复] a 为假" << endl;
    }
    cout << "  （a=true, b=false：修复版两个分支都不满足，无输出 → 符合预期）" << endl;
}

/* ---------- 2. switch 的 fallthrough 与 [[fallthrough]] ---------- */
// 真实行业场景：HTTP 状态码分发（nginx/各大 Web 框架的错误处理都有类似 switch）。
// 5xx 服务器错误码需要"先打日志，再统一归类"，用 fallthrough 表达这个流程。
static const char* http_status_msg(int code) {
    switch (code) {
        case 200:                                            // 单个 case：直接返回
            return "OK";
        case 301: case 302: case 303: case 307: case 308:    // 空 case 堆叠：5 个状态码
            return "重定向类";                                // 共享同一段代码（合法，无需属性）
        case 400: case 401: case 403: case 404: case 429:    // 空 case 堆叠同理
            return "客户端错误类";
        case 500: case 502: case 503:                        // 三个码都要"打日志 + 归类"
            cout << "  [日志] 记录 5xx 服务器错误码 " << code << endl;
            [[fallthrough]];                                 // C++17 属性：显式声明"有意贯穿"，
                                                             // 编译器据此不再警告（-Wimplicit-fallthrough）
        case 599:                                            // nginx 自定义：上游连接超时
            return "服务器错误类";                            // 500/502/503 打到日志后落到这里
        default:
            return "未知状态码";
    }
}

static void demo_fallthrough() {
    cout << "===== [2] fallthrough：空 case 堆叠 与 [[fallthrough]] =====" << endl;
    for (int code : {200, 404, 500, 503, 599, 999}) {
        cout << "  HTTP " << code << " -> " << http_status_msg(code) << endl;
    }
    cout << "  （500/502/503 会先打日志再落入 599 分支；其余码直接返回）" << endl;
}

/* ---------- 3. 跳转表优化：switch 与 if-else 链的等价实现对比 ---------- */
// 两个函数语义完全相同：case 0~7 连续密集（跳转表的最佳形态）。
// 实测证据（本机 g++ 15.2 -O2 反汇编，见文件末尾"运行结果与解析"）：
//   switch 版被编译成"边界检查 + 一次索引访存"：
//     cmp $0x7,%edi ; ja default          ← 越界检查（超出 7 走 default）
//     lea 0x2020(%rip),%rax               ← 常数表基址（.rodata 段）
//     mov (%rax,%rdi,4),%edx              ← 表[下标]*4 字节，一次内存访问拿到结果
//   .rodata 0x2020 处实测内容（小端）：
//     11 00 00 00 | 25 01 00 00 | 29 00 00 00 | 41 02 00 00
//     59 00 00 00 | 65 02 00 00 | c5 00 00 00 | 2b 03 00 00
//     = 17, 293, 41, 577, 89, 613, 197, 811 —— 与下面 case 一一对应
//   即：无论 8 个还是 1000 个连续 case，都恒定 1 次访存（O(1)）。
// 对比 if-else 链：均匀分布下平均比较 (N+1)/2 次，8 分支平均 4.5 次，
//   最坏 8 次；分支多时跳转表优势明显（这就是"跳转表优化"的由来）。
static int switch_dispatch(int c) {
    switch (c) {
        case 0: return 17;
        case 1: return 293;
        case 2: return 41;
        case 3: return 577;
        case 4: return 89;
        case 5: return 613;
        case 6: return 197;
        case 7: return 811;
        default: return -1;
    }
}

static int ifelse_dispatch(int c) {
    if (c == 0)      return 17;    // 逐条比较：等值判断走一条
    else if (c == 1) return 293;   // 命中概率均等时，平均 4.5 次比较
    else if (c == 2) return 41;
    else if (c == 3) return 577;
    else if (c == 4) return 89;
    else if (c == 5) return 613;
    else if (c == 6) return 197;
    else if (c == 7) return 811;
    else             return -1;
}

static void demo_jump_table() {
    cout << "===== [3] 跳转表优化：switch 与 if-else 链输出一致 =====" << endl;
    cout << "  switch 版 : ";
    for (int i = 0; i <= 8; ++i) cout << switch_dispatch(i) << " ";
    cout << endl;
    cout << "  if-else 版: ";
    for (int i = 0; i <= 8; ++i) cout << ifelse_dispatch(i) << " ";
    cout << endl;
    cout << "  （两种实现结果相同；性能与限制差异见注释与 README）" << endl;
}

/* ---------- 4. 真实场景：文本菜单（switch 做命令分发） ---------- */
static void demo_menu() {
    cout << "===== [4] 真实场景：命令行菜单 =====" << endl;
    // 用 istringstream 注入预置输入"1 3 2 0"，程序无交互直接跑完（规格硬性要求）
    std::istringstream input("1 3 2 0\n");
    int choice = -1;                              // -1 保证首次必进循环体
    do {
        cout << "  [菜单] 1=查询余额 2=转账 3=明细 0=退出 -> ";
        input >> choice;                          // 从注入流读取，替代 std::cin
        switch (choice) {                         // case 是整型常量：菜单编号天然适合
            case 1:  cout << "  -> 余额：¥12,345.67" << endl; break;
            case 2:  cout << "  -> 转账功能（演示分支）" << endl; break;
            case 3:  cout << "  -> 交易明细（演示分支）" << endl; break;
            case 0:  cout << "  -> 再见" << endl; break;
            default: cout << "  -> 非法输入 " << choice << "，请重试" << endl;
        }                                         // 每个 case 末尾 break：防止贯穿到下一项
    } while (choice != 0);
}

/* ---------- 5. 真实场景：状态机（词法分析器三态模型） ---------- */
// 状态机是 switch 最经典的工业用途：编译器词法分析、协议解析、
// 网络状态机（TCP 的 ESTABLISHED/CLOSE_WAIT 等）都是"状态 × 事件 → 新状态"。
// 这里实现一个微型词法状态机：普通 / 双引号字符串内 / // 行注释内。
enum class State { NORMAL, IN_STRING, IN_COMMENT };   // 三态：scoped enum，case 需写 State::

static void demo_fsm() {
    cout << "===== [5] 真实场景：词法分析状态机 =====" << endl;
    const char* line = "x = \"hello; world\"; // 注释; 里";
    State st = State::NORMAL;          // 初始状态：普通
    int in_string = 0;                 // 统计字符串内字符数（分号在字符串内不算注释）
    int in_comment = 0;                // 统计注释内字符数
    for (const char* p = line; *p != '\0'; ++p) {     // 逐字符扫描
        switch (st) {                                  // 按"当前状态"分发
            case State::NORMAL:
                if (*p == '"') st = State::IN_STRING;          // 遇到引号 → 进入字符串
                else if (*p == '/' && *(p + 1) == '/') {       // 遇到 // → 进入注释
                    st = State::IN_COMMENT;
                    ++p;                                       // 吃掉第二个 '/'，避免重复统计
                }
                break;
            case State::IN_STRING:
                if (*p == '"') st = State::NORMAL;             // 闭合引号 → 回普通态
                else ++in_string;                              // 字符串里的 ; 不算注释
                break;
            case State::IN_COMMENT:
                if (*p == '\n') st = State::NORMAL;            // 行注释到换行结束（本例无换行）
                else ++in_comment;
                break;
        }                                                      // 枚举全覆盖：无 default 也不警告
    }
    cout << "  输入行: " << line << endl;
    cout << "  字符串内字符 " << in_string << " 个（\"hello; world\" 含分号）" << endl;
    cout << "  注释内字符 " << in_comment << " 个（\" 注释; 里\" 里的分号是注释内容）" << endl;
}

/* ---------- 6. C++17：if 初始化语句（init-statement） ---------- */
// 模拟"资源打开"：返回文件描述符，失败返回 -1（POSIX open 的真实约定）
static int open_resource(const string& name) {
    return (name == "ok") ? 3 : -1;    // 只有名为 "ok" 的资源能打开，fd=3
}

static void demo_if_init() {
    cout << "===== [6] C++17：if 初始化语句 =====" << endl;
    // 经典场景一：容器查找（find 返回迭代器，判 end() 判断是否命中）
    std::unordered_map<string, int> price = {{"apple", 5}, {"banana", 3}};
    if (auto it = price.find("apple"); it != price.end()) {   // 初始化 + 条件写在一起
        cout << "  apple 单价 " << it->second << " 元（find 命中）" << endl;
    } else {
        cout << "  未找到" << endl;
    }
    // 经典场景二：错误码检查——临时变量作用域只限 if/else 内，
    // 离开 if 后 it / fd 立即失效，杜绝"用完忘了"的悬垂变量
    if (auto fd = open_resource("ok"); fd >= 0) {
        cout << "  资源打开成功，fd=" << fd << "（POSIX 约定 fd>=0 为成功）" << endl;
    } else {
        cout << "  资源打开失败，errno=" << fd << endl;
    }
    // C++17 同时支持 switch 初始化语句：初始化表达式先求值，再进入 switch
    switch (auto fd = open_resource("missing"); fd) {
        case -1: cout << "  打开 missing 失败：走 switch 的 -1 分支" << endl; break;
        default: cout << "  fd=" << fd << endl; break;
    }
}

int main() {
    // 依次运行全部演示，每个演示独立成段，便于对照"运行结果与解析"
    demo_dangling_else();
    demo_fallthrough();
    demo_jump_table();
    demo_menu();
    demo_fsm();
    demo_if_init();
    return 0;    // 正常退出码 0
}

/*
 * ============================================================
 *  运行结果与解析（真实编译运行，输出原样粘贴）
 *  ------------------------------------------------------------
 *  编译命令：
 *    g++ -std=c++17 -Wall -Wextra -pedantic 01_if与switch.cpp -o /tmp/01_if与switch.bin
 *  运行命令：
 *    /tmp/01_if与switch.bin
 *
 *  实际输出：
 *  ===== [1] 悬空 else：else 绑定最近的未配对 if =====
 *    [陷阱] 实际绑定内层 if(b)：b 为假 → 打印这行
 *    （a=true, b=false：修复版两个分支都不满足，无输出 → 符合预期）
 *  ===== [2] fallthrough：空 case 堆叠 与 [[fallthrough]] =====
 *    HTTP 200 -> OK
 *    HTTP 404 -> 客户端错误类
 *    HTTP 500 ->   [日志] 记录 5xx 服务器错误码 500
 *    服务器错误类
 *    HTTP 503 ->   [日志] 记录 5xx 服务器错误码 503
 *    服务器错误类
 *    HTTP 599 -> 服务器错误类
 *    HTTP 999 -> 未知状态码
 *    （500/502/503 会先打日志再落入 599 分支；其余码直接返回）
 *  ===== [3] 跳转表优化：switch 与 if-else 链输出一致 =====
 *    switch 版 : 17 293 41 577 89 613 197 811 -1
 *    if-else 版: 17 293 41 577 89 613 197 811 -1
 *    （两种实现结果相同；性能与限制差异见注释与 README）
 *  ===== [4] 真实场景：命令行菜单 =====
 *    [菜单] 1=查询余额 2=转账 3=明细 0=退出 ->   -> 余额：¥12,345.67
 *    [菜单] 1=查询余额 2=转账 3=明细 0=退出 ->   -> 交易明细（演示分支）
 *    [菜单] 1=查询余额 2=转账 3=明细 0=退出 ->   -> 转账功能（演示分支）
 *    [菜单] 1=查询余额 2=转账 3=明细 0=退出 ->   -> 再见
 *  ===== [5] 真实场景：词法分析状态机 =====
 *    输入行: x = "hello; world"; // 注释; 里
 *    字符串内字符 12 个（"hello; world" 含分号）
 *    注释内字符 12 个（" 注释; 里" 里的分号是注释内容）
 *  ===== [6] C++17：if 初始化语句 =====
 *    apple 单价 5 元（find 命中）
 *    资源打开成功，fd=3（POSIX 约定 fd>=0 为成功）
 *    打开 missing 失败：走 switch 的 -1 分支
 *  ------------------------------------------------------------
 *  逐段解析：
 *  [1] 陷阱行打印了 else 分支 → 铁证：else 归内层 if(b) 所有。
 *      修复版（花括号）a=true、b=false 时内外两层 if 都不满足，无输出，
 *      与"缩进直觉"一致——花括号把绑定关系固化，这是唯一可靠写法。
 *      编译时那条 -Wdangling-else 警告正是指向这里的嵌套 if。
 *  [2] 看 500 与 503 的两行输出：第一行"HTTP 500 -> "先打印，
 *      然后函数体内的日志行出现，最后函数返回的字符串另起一行。
 *      这个换行是 cout 的时序造成的：主流程先输出"HTTP 500 -> "，
 *      再调用 http_status_msg()——函数内部 cout 打日志，函数返回
 *      const char* 后主流程才把返回值打印出来。[[fallthrough]] 让
 *      500/502/503 执行完日志后继续穿过 case 599 的代码。
 *      200/404/599/999 无日志直接返回。若去掉 [[fallthrough]]，
 *      -Wall（内含 -Wimplicit-fallthrough）会报
 *      warning: this statement may fall through，编译器逼你表态。
 *  [3] 两版输出逐字节一致（含 default 的 -1），语义等价；
 *      差异只在机器码：switch 版反汇编为 cmp+ja 越界检查后
 *      mov (%rax,%rdi,4),%edx 一次索引访存（常数表在 .rodata 0x2020，
 *      实测内容 11 00 00 00=17、25 01 00 00=293、29 00 00 00=41…），
 *      即 O(1)；if-else 链均匀命中时平均比较 4.5 次（8 分支）。
 *  [4] 注入流 "1 3 2 0" 依次命中 case 1/3/2/0，default 未触发；
 *      choice==0 时循环终止——菜单循环用 do-while 保证至少显示一次。
 *  [5] 字符串内 12 = "hello; world" 的 12 个 ASCII 字符；
 *      注释内 12 = 空格1 + "注释"各 3 字节 + 分号1 + 空格1 + "里"3 字节
 *      （UTF-8 中文每字 3 字节，程序按字节计数）——同一分号在不同
 *      状态下语义不同（字符串里的 ; 是普通字符，注释里的 ; 是注释
 *      内容），这正是状态机存在的意义；顺带印证：逐字节处理 UTF-8
 *      文本时"字符数 ≠ 字节数"，工业上用 wchar_t/char32_t 或
 *      专门的编码库来按字符遍历。
 *  [6] find 命中 apple（5 元）；open_resource("ok") 返回 3 走成功分支；
 *      open_resource("missing") 返回 -1，switch 初始化语句直接分发到
 *      case -1。it/fd 的作用域都被限制在各自 if/switch 内。
 * ============================================================
 */
