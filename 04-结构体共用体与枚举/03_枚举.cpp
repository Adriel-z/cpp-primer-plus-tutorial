// ============================================================
// 文件：03_枚举.cpp
// 知识点：枚举 —— 传统 enum 的问题 / enum class（C++11 强类型
//         枚举）的作用域与隐式转换限制 / 底层类型（enum class
//         : uint8_t）/ switch 与枚举配合 / 真实用法：TCP 状态机
//         与错误码（errno）
// 对应教材：《C++ Primer Plus（第6版）》第 4 章"复合类型"中
//           4.6 节"枚举"。叙事位置：共用体之后 —— 用符号名
//           代替魔法数字，让代码可读、可维护。
// 学习目标：
//   1. 理解传统 enum 的两个缺陷：枚举值泄漏到外层作用域、
//      可隐式转换成 int（导致类型检查形同虚设）
//   2. 掌握 enum class 的强类型语义：必须带作用域限定符、
//      禁止隐式转换、可指定底层类型
//   3. 会用枚举 + switch 写出编译器帮你查漏的清晰分支
//   4. 用两个真实场景体会枚举的工程价值：TCP 状态机（RFC 793
//      的 11 个真实状态）与 POSIX 错误码（errno 真实取值）
// 编译运行：
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_枚举.cpp -o /tmp/03_枚举.bin
//   /tmp/03_枚举.bin
// 运行环境：g++ 15.2 / Ubuntu 26.04 / x86-64
// ============================================================

#include <cstdint>   // uint8_t：底层类型用 1 字节整数，控制枚举的内存占用
#include <cstdio>    // printf：十六进制/整数格式化输出
#include <iostream>  // std::cout 标准输出

// ---------- 一、各种枚举定义 ----------

// 传统枚举（C 风格，C++11 之前唯一的写法）：枚举值默认从 0 开始逐个加 1
enum Color { RED, GREEN, BLUE };   // RED=0, GREEN=1, BLUE=2

// 强类型枚举（C++11）：enum class + 花括号；默认底层类型是 int
enum class Direction { North, East, South, West };  // North=0 ... West=3

// switch 演示用的动作枚举（游戏指令）
enum class Action { Move, Stop, Turn, Attack };     // 移动/停下/转身/攻击

// 指定底层类型：enum class 名字 : 类型 { ... }
enum class Level : uint8_t { Low, Mid, High };      // 底层 uint8_t → 1 字节
enum class BigLevel { Low, Mid, High };             // 不写 = 默认 int → 4 字节

// 真实场景 1：TCP 状态机（RFC 793 规定的 11 个真实状态）
// 底层 uint8_t：状态编号 0~10，1 字节足够；状态机在每台主机上要存海量连接
enum class TcpState : uint8_t {
    CLOSED = 0,      // 无连接（初始状态）
    LISTEN,          // 服务器监听
    SYN_SENT,        // 客户端已发出 SYN
    SYN_RCVD,        // 已收到 SYN（服务器端）
    ESTABLISHED,     // 连接建立，可以传数据了
    FIN_WAIT_1,      // 主动关闭：已发 FIN，等对方 ACK
    FIN_WAIT_2,      // 主动关闭：已收 ACK，等对方 FIN
    TIME_WAIT,       // 关闭后等待 2MSL（Linux 上约 240 秒）确保旧包消失
    CLOSE_WAIT,      // 被动关闭：已收 FIN，等应用层 close
    LAST_ACK,        // 被动关闭：应用层已 close，等最后一个 ACK
    CLOSING          // 双方几乎同时发 FIN（罕见）
};                   // 状态编号 0~10，全部放进 1 字节

// TCP 状态机的"事件"：触发状态转移的输入
enum class TcpEvent : uint8_t {
    CONNECT,     // 应用层发起连接
    SYN_RCVD,    // 收到 SYN（三次握手第二步）
    ACK_RCVD,    // 收到 ACK
    FIN_SENT,    // 主动发送了 FIN
    FIN_RCVD,    // 收到 FIN
    TIMEOUT      // 定时器超时（TIME_WAIT 的 2MSL 到期）
};

// 真实场景 2：错误码。Linux errno 的真实取值：ENOENT=2（文件不存在）、
// ENOMEM=12（内存不足）、EINVAL=22（参数无效）—— 用枚举给错误码起名，
// 代码里写 ErrCode::FILE_NOT_FOUND 而不是魔法数字 2
enum class ErrCode : uint8_t {
    OK = 0,             // 成功
    FILE_NOT_FOUND = 2, // 对应 errno 的 ENOENT
    OUT_OF_MEMORY = 12, // 对应 errno 的 ENOMEM
    INVALID_ARG = 22    // 对应 errno 的 EINVAL
};

// ---------- 二、函数：模拟解析配置文件，返回错误码 ----------

// 真实函数会做文件 IO，这里用字符串内容模拟三种失败路径；
// 返回类型用 ErrCode —— 调用方 switch 一下就能看清所有可能结果
ErrCode parse_config(const char* content) {
    if (content == nullptr) return ErrCode::INVALID_ARG;    // 空指针：参数无效
    if (content[0] == '\0') return ErrCode::FILE_NOT_FOUND; // 空内容：模拟文件不存在
    if (content[0] == '!')  return ErrCode::OUT_OF_MEMORY;  // '!' 开头：模拟分配内存失败
    return ErrCode::OK;                                     // 其余视为解析成功
}

// ---------- 三、函数：TCP 状态机单步转移 ----------

// 辅助函数：状态编号 → 名字。switch 覆盖全部枚举值（编译器帮你查漏）
const char* state_name(TcpState s) {
    switch (s) {
        case TcpState::CLOSED:      return "CLOSED";      // 无连接
        case TcpState::LISTEN:      return "LISTEN";      // 监听
        case TcpState::SYN_SENT:    return "SYN_SENT";    // 已发 SYN
        case TcpState::SYN_RCVD:    return "SYN_RCVD";    // 已收 SYN
        case TcpState::ESTABLISHED: return "ESTABLISHED"; // 连接建立
        case TcpState::FIN_WAIT_1:  return "FIN_WAIT_1";  // 主动关闭①
        case TcpState::FIN_WAIT_2:  return "FIN_WAIT_2";  // 主动关闭②
        case TcpState::TIME_WAIT:   return "TIME_WAIT";   // 等 2MSL
        case TcpState::CLOSE_WAIT:  return "CLOSE_WAIT";  // 被动关闭等待
        case TcpState::LAST_ACK:    return "LAST_ACK";    // 最后确认
        case TcpState::CLOSING:     return "CLOSING";     // 双方同时关闭
    }
    return "?";  // 枚举可能被 static_cast 出非法值，兜底返回（否则编译器告警"缺 return"）
}

// 辅助函数：事件编号 → 名字
const char* event_name(TcpEvent e) {
    switch (e) {
        case TcpEvent::CONNECT:   return "CONNECT";    // 发起连接
        case TcpEvent::SYN_RCVD:  return "SYN_RCVD";   // 收到 SYN
        case TcpEvent::ACK_RCVD:  return "ACK_RCVD";   // 收到 ACK
        case TcpEvent::FIN_SENT:  return "FIN_SENT";   // 发出 FIN
        case TcpEvent::FIN_RCVD:  return "FIN_RCVD";   // 收到 FIN
        case TcpEvent::TIMEOUT:   return "TIMEOUT";    // 超时
    }
    return "?";  // 同上，兜底
}

// 输入(当前状态, 事件) → 输出(新状态)；switch 查"转移表"是状态机的标准写法
TcpState step(TcpState cur, TcpEvent ev) {
    switch (cur) {                    // 按当前状态分支
        case TcpState::CLOSED:        // 初始态
            if (ev == TcpEvent::CONNECT) return TcpState::SYN_SENT;  // 客户端发起连接
            break;                    // 事件不匹配则跳出 switch，保持原状态
        case TcpState::SYN_SENT:      // 客户端已发 SYN
            if (ev == TcpEvent::SYN_RCVD) return TcpState::SYN_RCVD; // 收到 SYN+ACK
            break;
        case TcpState::SYN_RCVD:      // 握手第二步
            if (ev == TcpEvent::ACK_RCVD) return TcpState::ESTABLISHED; // 第三次握手完成
            break;
        case TcpState::ESTABLISHED:   // 连接已建立
            if (ev == TcpEvent::FIN_SENT) return TcpState::FIN_WAIT_1;  // 主动关闭
            break;
        case TcpState::FIN_WAIT_1:    // 主动关闭中
            if (ev == TcpEvent::FIN_RCVD) return TcpState::TIME_WAIT;   // 对方也关了
            break;
        case TcpState::TIME_WAIT:     // 等待 2MSL
            if (ev == TcpEvent::TIMEOUT) return TcpState::CLOSED;       // 超时回到初始
            break;
        default:                      // 其余状态（LISTEN/FIN_WAIT_2/CLOSE_WAIT 等）
            break;                    // 真实实现里这里应记日志或告警，这里静默忽略
    }
    return cur;                       // 没有合法转移：状态保持不变
}

// ---------- 四、主程序 ----------

int main() {
    // ========== 演示 1：传统 enum 的两个缺陷 ==========
    std::cout << "===== 演示 1：传统 enum 的问题 =====\n";
    // RED/GREEN/BLUE 直接进入外层作用域（不需要 Color:: 前缀），默认值 0/1/2
    std::cout << "RED=" << RED << " GREEN=" << GREEN << " BLUE=" << BLUE << "\n";
    // 缺陷 1：隐式转换成 int —— 枚举值可以参与算术运算，编译器不拦
    std::cout << "RED + GREEN = " << RED + GREEN
              << "（隐式转 int 参与算术，本应报错却放行）\n";
    // 缺陷 2：与 int 直接比较也合法 —— 枚举的类型检查形同虚设
    std::cout << "RED == 0 ? " << (RED == 0 ? "true" : "false")
              << "（enum 与 int 比较，编译器放行）\n\n";

    // ========== 演示 2：enum class 强类型语义 ==========
    std::cout << "===== 演示 2：enum class（C++11 强类型枚举） =====\n";
    // 必须带作用域限定符访问：Direction::North
    // 下面两行如果取消注释会编译失败（正好是它俩的区别，注释里说明）：
    //   int n = Direction::North;   // 错误：不能隐式转 int
    //   Direction d = 3;            // 错误：没有 int → 枚举的隐式转换
    Direction d = Direction::East;   // 正确用法：显式写出枚举名
    std::cout << "Direction::East 显式转 int = " << static_cast<int>(d) << "\n";
    // 显式转换是双向的：整数 → 枚举（真实代码里协议解析后常用）
    Direction d2 = static_cast<Direction>(2);
    std::cout << "static_cast<Direction>(2) == South ? "
              << (d2 == Direction::South ? "true" : "false") << "\n";
    // 注意 static_cast 不做范围检查：转 999 不会报错，越界要自己校验
    std::cout << "static_cast<Direction>(999) 不报错 —— 越界转换需自行校验\n\n";

    // ========== 演示 3：底层类型决定内存占用 ==========
    std::cout << "===== 演示 3：底层类型与内存占用 =====\n";
    // 指定 uint8_t 后枚举只占 1 字节；不指定默认 int 占 4 字节
    std::cout << "sizeof(Level : uint8_t)   = " << sizeof(Level) << " 字节\n";
    std::cout << "sizeof(BigLevel 默认 int) = " << sizeof(BigLevel) << " 字节\n";
    // 底层类型同时限定了取值范围：uint8_t 只能装 0~255，
    // 写 enum class E : uint8_t { X = 300 }; 会直接编译报错（注释说明，不写进代码）
    std::cout << "底层 uint8_t 的 Level 装得下 0~255；枚举值超界会在编译期报错\n\n";

    // ========== 演示 4：switch 与枚举的黄金组合 ==========
    std::cout << "===== 演示 4：switch + 枚举 =====\n";
    Action a = Action::Turn;           // 假设游戏角色收到"转身"指令
    switch (a) {                       // switch 直接判断枚举；每个 case 写完整枚举名
        case Action::Move:   std::cout << "角色移动\n";   break;
        case Action::Stop:   std::cout << "角色停下\n";   break;
        case Action::Turn:   std::cout << "角色转身\n";   break;
        case Action::Attack: std::cout << "角色攻击\n";   break;
        default:             std::cout << "未知动作\n";   break;  // default 兜底防漏
    }
    // 配合说明：枚举成员增加/改名时，编译器会帮忙查漏 —— 没有 default 且漏了
    // 某个枚举值的 switch 会触发 -Wswitch 警告（-Wall 已包含）
    std::cout << "\n";

    // ========== 演示 5：真实用法一 —— TCP 状态机 ==========
    std::cout << "===== 演示 5：TCP 状态机（RFC 793 简化版） =====\n";
    // 用数组把"事件序列"排好，模拟客户端一次完整的连接-关闭生命周期
    TcpEvent seq[] = { TcpEvent::CONNECT,    // 1. 发起连接
                       TcpEvent::SYN_RCVD,   // 2. 收到 SYN+ACK
                       TcpEvent::ACK_RCVD,   // 3. 完成三次握手
                       TcpEvent::FIN_SENT,   // 4. 主动关闭
                       TcpEvent::FIN_RCVD,   // 5. 对方也关闭
                       TcpEvent::TIMEOUT };  // 6. 2MSL 超时
    TcpState st = TcpState::CLOSED;          // 初始状态：无连接
    std::cout << "初始状态: " << state_name(st) << "\n";
    for (int i = 0; i < 6; ++i) {            // 依次喂入每个事件
        TcpState next = step(st, seq[i]);    // 状态机走一步
        // 打印"当前状态 + 事件 -> 新状态"，比只印编号直观得多
        std::cout << "事件 " << (i + 1) << " (" << event_name(seq[i])
                  << "): " << state_name(st) << " -> " << state_name(next) << "\n";
        st = next;                           // 更新当前状态
    }
    std::cout << "最终状态: " << state_name(st) << "（回到 CLOSED，一次完整生命周期）\n\n";

    // ========== 演示 6：真实用法二 —— 错误码（errno 风格） ==========
    std::cout << "===== 演示 6：错误码（errno 真实取值） =====\n";
    // 三种输入：正常配置 / 空内容（文件不存在）/ '!' 开头（内存不足）
    const char* inputs[] = {"key=value", "", "!"};
    for (int i = 0; i < 3; ++i) {
        ErrCode ec = parse_config(inputs[i]);   // 解析并拿回错误码
        switch (ec) {                           // switch 错误码：所有分支一目了然
            case ErrCode::OK:              std::cout << "输入 " << i << ": 解析成功\n";        break;
            case ErrCode::FILE_NOT_FOUND:  std::cout << "输入 " << i << ": 文件不存在(errno=2)\n"; break;
            case ErrCode::OUT_OF_MEMORY:   std::cout << "输入 " << i << ": 内存不足(errno=12)\n";  break;
            case ErrCode::INVALID_ARG:     std::cout << "输入 " << i << ": 参数无效(errno=22)\n";  break;
        }
    }
    // 序列化：底层 uint8_t 的错误码可以 1 字节写日志/发网络（真实做法）
    uint8_t wire = static_cast<uint8_t>(ErrCode::FILE_NOT_FOUND);  // 显式转回整数
    printf("错误码序列化为 1 字节: %u（接收端再 static_cast 回 ErrCode）\n", wire);
    return 0;  // 正常退出
}

// ============================================================
// 运行结果与解析
//
// 编译命令（零警告通过）：
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_枚举.cpp -o /tmp/03_枚举.bin
//
// 真实运行输出（原样粘贴）：
// ------------------------------------------------------------------
// ===== 演示 1：传统 enum 的问题 =====
// RED=0 GREEN=1 BLUE=2
// RED + GREEN = 1（隐式转 int 参与算术，本应报错却放行）
// RED == 0 ? true（enum 与 int 比较，编译器放行）
//
// ===== 演示 2：enum class（C++11 强类型枚举） =====
// Direction::East 显式转 int = 1
// static_cast<Direction>(2) == South ? true
// static_cast<Direction>(999) 不报错 —— 越界转换需自行校验
//
// ===== 演示 3：底层类型与内存占用 =====
// sizeof(Level : uint8_t)   = 1 字节
// sizeof(BigLevel 默认 int) = 4 字节
// 底层 uint8_t 的 Level 装得下 0~255；枚举值超界会在编译期报错
//
// ===== 演示 4：switch + 枚举 =====
// 角色转身
//
// ===== 演示 5：TCP 状态机（RFC 793 简化版） =====
// 初始状态: CLOSED
// 事件 1 (CONNECT): CLOSED -> SYN_SENT
// 事件 2 (SYN_RCVD): SYN_SENT -> SYN_RCVD
// 事件 3 (ACK_RCVD): SYN_RCVD -> ESTABLISHED
// 事件 4 (FIN_SENT): ESTABLISHED -> FIN_WAIT_1
// 事件 5 (FIN_RCVD): FIN_WAIT_1 -> TIME_WAIT
// 事件 6 (TIMEOUT): TIME_WAIT -> CLOSED
// 最终状态: CLOSED（回到 CLOSED，一次完整生命周期）
//
// ===== 演示 6：错误码（errno 真实取值） =====
// 输入 0: 解析成功
// 输入 1: 文件不存在(errno=2)
// 输入 2: 内存不足(errno=12)
// 错误码序列化为 1 字节: 2（接收端再 static_cast 回 ErrCode）
// ------------------------------------------------------------------
//
// 逐行解析：
// 1. 演示 1 第一行 RED=0 GREEN=1 BLUE=2：传统枚举不写值就自动从 0 递增，
//    这是"默认编号"规则。后两行暴露两个缺陷：RED+GREEN=1 说明枚举值被隐式
//    转换成 int 参与算术（本应是编译错误）；RED==0 为 true 说明枚举可以和
//    int 直接比较 —— 类型检查形同虚设，函数参数传错类型编译器也不拦，
//    这是大量 C 代码 bug 的温床。
// 2. 演示 2：East 显式转 int = 1（枚举值按声明顺序 0/1/2/3）；
//    static_cast<Direction>(2) 转回枚举后与 South 相等 —— 显式转换是双向的；
//    第三行强调 static_cast 不做范围检查：999 也能转，所以"从外部数据构造
//    枚举"时必须自己先校验取值范围，否则 switch 会掉进 default 甚至未定义
//    分支。对比演示 1：enum class 的枚举值不能隐式转 int、必须带作用域前缀
//    （Direction::North），这两条约束正是"强类型"的全部含义。
// 3. 演示 3：1 字节 vs 4 字节 —— 底层类型直接决定枚举在内存里的体积。真实
//    场景里每台服务器同时维护数十万条 TCP 连接（每条存一个状态），状态从
//    4 字节压到 1 字节省的是"连接数 × 3 字节"的量级；错误码用 uint8_t 则
//    可以 1 字节写日志、进网络包。枚举值超出底层类型范围（如 uint8_t 装
//    300）会在编译期直接报错，这层保护也是指定底层类型的好处。
// 4. 演示 4：switch(a) 命中 Action::Turn 输出"角色转身"—— 枚举+switch 的
//    可读性来自"每个分支都有名字"。更重要的是编译器协作：不带 default 的
//    switch 若漏掉某个枚举值，-Wall 里的 -Wswitch 会告警；新加一个枚举值
//    时编译器会"逼"你检查所有 switch 是否要补分支 —— 改代码不怕漏。
// 5. 演示 5 的六行转移完整还原了一次真实的 TCP 客户端生命周期：
//    CLOSED --CONNECT--> SYN_SENT（发 SYN）
//    SYN_SENT --SYN_RCVD--> SYN_RCVD（收 SYN+ACK）
//    SYN_RCVD --ACK_RCVD--> ESTABLISHED（三次握手完成）
//    ESTABLISHED --FIN_SENT--> FIN_WAIT_1（主动关闭）
//    FIN_WAIT_1 --FIN_RCVD--> TIME_WAIT（对方也关了）
//    TIME_WAIT --TIMEOUT--> CLOSED（2MSL 到期；Linux 上 TIME_WAIT 实测约
//    240 秒，因为 MSL 通常取 120 秒）。状态机用"状态×事件"查表代替一坨
//    if-else，新增状态/事件只需在枚举和 switch 里各加一处 —— 枚举让这张
//    表"可命名、可查漏"，这是网络协议栈、游戏 AI、UI 流程控制的标准写法。
// 6. 演示 6：三种输入分别命中 OK / FILE_NOT_FOUND / OUT_OF_MEMORY，
//    错误码取值 2/12/22 对应 Linux errno 的真实值（ENOENT/ENOMEM/EINVAL）——
//    真实项目里错误码几乎都用枚举定义，杜绝魔法数字；最后一行演示序列化：
//    static_cast<uint8_t> 把错误码压成 1 字节发到网络/写进日志，接收端再
//    static_cast 回 ErrCode —— 底层类型 uint8_t 在这里兑现了它的工程价值。
// ============================================================
