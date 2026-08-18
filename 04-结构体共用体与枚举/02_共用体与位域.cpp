// ============================================================
// 文件：02_共用体与位域.cpp
// 知识点：共用体 union（共享内存 / sizeof=最大成员 / 协议解析 /
//         类型双关）与位域 bit-field（1 字节打包多个标志位 /
//         TCP 头标志 / 寄存器位操作）
// 对应教材：《C++ Primer Plus（第6版）》第 4 章"复合类型"中
//           4.5 节"共用体"与 4.6 节"枚举"。叙事位置：紧接在
//           结构体之后 —— 结构体让"一个变量装多种数据"，
//           共用体让"一块内存有多种解读方式"。
// 学习目标：
//   1. 理解 union 的本质：所有成员共享同一块内存，sizeof 等于
//      最大成员的大小；成员地址完全相同
//   2. 掌握"同一块缓冲区按不同字段类型读取"的协议解析思路，
//      以及网络字节序（大端）与 x86 主机字节序（小端）的差异
//   3. 理解类型双关（type punning）：union 双关是 GCC 扩展、
//      标准 C++ 上未定义；memcpy 才是可移植做法（C++20 后
//      用 std::bit_cast）
//   4. 会用位域把多个标志位打包进 1 个字节，并理解位域布局
//      是实现定义的 —— 所以真实网络栈（Linux 内核）用位掩码
//      而不是位域
// 编译运行：
//   g++ -std=c++17 -Wall -Wextra -pedantic 02_共用体与位域.cpp -o /tmp/02_共用体与位域.bin
//   /tmp/02_共用体与位域.bin
// 运行环境：g++ 15.2 / Ubuntu 26.04 / x86-64（小端，System V ABI）
// ============================================================

#include <arpa/inet.h>  // ntohl：把网络字节序（大端）转成主机字节序（x86 小端）——真实网络编程函数
#include <cstdint>      // uint8_t / uint32_t：定宽整数，网络协议与位域的标准搭档
#include <cstdio>       // printf：十六进制格式化输出
#include <cstring>      // std::memcpy：标准允许的"读对象表示"方式（类型双关的正规做法）
#include <iostream>     // std::cout 标准输出

// ---------- 一、演示 1 用的共用体 ----------

// union：所有成员从同一地址开始，共享同一块内存 —— 大小 = 最大成员，而不是成员之和
union Value {
    char   c;  // 1 字节
    int    i;  // 4 字节
    double d;  // 8 字节 —— 最大成员，所以 sizeof(Value) = 8
};             // 同一时刻只有一个成员"活跃"（最后写入的那个）

// ---------- 二、演示 2 用的共用体（协议解析/类型双关） ----------

// 真实场景：同一块 4 字节网络缓冲区，既要按原始字节看，又要按整数看
union WireView {
    uint8_t  bytes[4];  // 视角 1：原始字节（网卡收上来的样子）
    uint32_t word;      // 视角 2：4 字节整数
};                      // sizeof = 4：两种视角共用同一块内存

// 类型双关：把 float 的 IEEE 754 位模式当成整数读出来（调试/序列化浮点数的常用招）
union FloatBits {
    float    f;  // 浮点视角
    uint32_t u;  // 整数视角 —— 读出来就是 f 的位模式
};               // sizeof = 4：float 与 uint32_t 恰好同宽

// ---------- 三、位域演示用的结构体 ----------

// 位域 bit-field：成员后面写 ":位数"，多个小字段挤进同一个字节
// 3 个 1 位标志位打包进 1 个字节 —— 真实场景：配置开关、权限位
// 注意位域声明类型：unsigned int 的位域按 4 字节分配单元（首次实测 sizeof=4），
// 用 unsigned char 声明才真正按 1 字节打包（实测 sizeof=1）
struct FlagByte {
    unsigned char visible : 1;  // bit0：是否可见
    unsigned char locked  : 1;  // bit1：是否锁定
    unsigned char dirty   : 1;  // bit2：是否已修改
    unsigned char unused  : 5;  // bit3-7：预留，凑满 1 字节（宽度总和=8 → 占 1 字节）
};                              // sizeof = 1

// 真实场景 2：嵌入式/驱动里最常见的"寄存器访问" —— union 管字节、位域管每一位
// 一个 8 位控制寄存器：bit0 使能、bit1-2 工作模式、bit3 中断使能、bit4-7 保留
union Reg8 {
    unsigned char byte;                 // 整个寄存器按 1 字节读写（写硬件寄存器）
    struct {                            // 或者按位读写（改某一位不影响其他位）
        unsigned char en   : 1;         // bit0
        unsigned char mode : 2;         // bit1-2
        unsigned char irq  : 1;         // bit3
        unsigned char rsv  : 4;         // bit4-7
    } bits;                             // 注意：位域布局是实现定义的（见文末解析）
};                                      // sizeof = 1

// ---------- 四、演示 4 用到的 TCP 头标志（RFC 793 真实位位置） ----------

// TCP 头第 13 字节的低 6 位是 6 个标志位，RFC 793 规定：
// FIN=bit0(0x01) SYN=bit1(0x02) RST=bit2(0x04) PSH=bit3(0x08)
// ACK=bit4(0x10) URG=bit5(0x20)。真实网络栈用位掩码而不是位域：
const unsigned char TCP_FIN = 0x01;  // 结束连接
const unsigned char TCP_SYN = 0x02;  // 同步序列号（连接建立）
const unsigned char TCP_RST = 0x04;  // 重置连接
const unsigned char TCP_PSH = 0x08;  // 立即推送数据
const unsigned char TCP_ACK = 0x10;  // 确认号有效
const unsigned char TCP_URG = 0x20;  // 紧急指针有效

// ---------- 五、主程序 ----------

int main() {
    // ========== 演示 1：union 的基本性质 ==========
    std::cout << "===== 演示 1：union 所有成员共享同一块内存 =====\n";
    // sizeof = 最大成员 8（double），而不是 1+4+8=13 —— union 不把成员依次排开
    std::cout << "sizeof(union Value) = " << sizeof(Value)
              << "（= 最大成员 double 的 8 字节，而非 1+4+8=13）\n";
    Value v;                      // 造一个共用体实例（此时还没写入任何成员）
    v.c = 'A';                    // 激活 char 成员：写入 1 字节
    // 三个成员的地址完全相同：它们从同一个地址开始
    std::cout << "&v.c = " << static_cast<const void*>(&v.c) << "\n";
    std::cout << "&v.i = " << static_cast<const void*>(&v.i) << "\n";
    std::cout << "&v.d = " << static_cast<const void*>(&v.d) << "（三地址完全相同）\n";
    v.d = 3.14;                   // 改激活 double 成员：覆盖了之前写的 'A'
    // 读"非活跃成员"：标准 C++ 上未定义行为（GCC 允许，当作垃圾位模式输出）
    // 输出的是 3.14 的 IEEE 754 位模式被当成 int 解释的结果 —— 这正是"别这么读"的演示
    std::cout << "写入 d=3.14 后读 i（非活跃成员）: " << v.i
              << "（垃圾值，标准上未定义，仅演示）\n\n";

    // ========== 演示 2：协议解析 —— 同一块缓冲区换着类型读 ==========
    std::cout << "===== 演示 2：协议解析与类型双关 =====\n";
    // 2a：模拟网卡收到 4 字节数据（网络字节序 = 大端，先到的字节是高位）
    WireView wv;                              // 4 字节缓冲区，两个视角
    wv.bytes[0] = 0x01;                       // 网络上的第 1 个字节
    wv.bytes[1] = 0x02;                       // 第 2 个字节
    wv.bytes[2] = 0x03;                       // 第 3 个字节
    wv.bytes[3] = 0x04;                       // 第 4 个字节
    // 直接按 uint32_t 读：x86 是小端（低字节在低地址），得到 0x04030201
    printf("按 uint32_t 直读（x86 小端）    = 0x%08x\n", wv.word);
    // 真实网络代码里必须转字节序：ntohl 把网络序(大端)转成主机序(小端)
    printf("ntohl 转主机序后              = 0x%08x\n", ntohl(wv.word));

    // 2b：类型双关 —— 把 3.14f 的位模式读出来
    FloatBits fb;                 // 4 字节共用体：f 和 u 共享内存
    fb.f = 3.14f;                 // 写入浮点数
    // union 双关：GCC 支持、实测输出 0x4048f5c3；但标准 C++ 规定读非活跃成员未定义，
    // 严格可移植的代码不这么写（C++20 用 std::bit_cast）
    printf("union 双关读 3.14f 位模式    = 0x%08x\n", fb.u);
    // 标准做法：memcpy 把对象表示拷进同宽整数 —— 保证可移植、无未定义行为
    float f = 3.14f;              // 原始浮点数
    uint32_t bits = 0;            // 接收位模式的整数
    static_assert(sizeof(f) == sizeof(bits), "float 与 uint32_t 必须同宽");  // 编译期防呆
    std::memcpy(&bits, &f, sizeof(bits));   // 逐字节拷贝对象表示（标准允许）
    printf("memcpy 读 3.14f 位模式      = 0x%08x\n\n", bits);

    // ========== 演示 3：位域 —— 1 个字节打包 3 个标志位 ==========
    std::cout << "===== 演示 3：位域打包标志位 =====\n";
    FlagByte fg{};                // 值初始化：所有位清零
    fg.visible = 1;               // 置 bit0
    fg.dirty   = 1;               // 置 bit2 —— visible+dirty = 0000 0101
    // 把位域结构体逐字节拷出来看底层值（读对象表示，标准允许）
    unsigned char raw = 0;        // 用来接收打包后的 1 个字节
    std::memcpy(&raw, &fg, sizeof(fg));  // sizeof(fg)=1
    printf("sizeof(FlagByte) = %zu；visible=1,dirty=1 → 字节 0x%02x\n",
           sizeof(fg), raw);      // 预期 0x05
    // 用变量赋值演示"越界截断"：常量 3 直接赋给 1 位字段会触发 -Woverflow 告警
    // （-Wextra 要求零警告），改成运行时变量赋值，截断行为一模一样
    unsigned int overflow_val = 3;      // 想塞进 1 位字段的值：二进制 11
    fg.locked = overflow_val;           // 1 位装不下 3，高位被丢弃 → locked 变 1
    std::memcpy(&raw, &fg, sizeof(fg));
    printf("locked=3（越界）→ 字节 0x%02x，locked 实际变成 %u（高位被截断）\n\n",
           raw, fg.locked);       // 预期 0x07 且 locked==1

    // ========== 演示 4：寄存器位操作（union + 位域组合） ==========
    std::cout << "===== 演示 4：寄存器访问（union 管字节、位域管位） =====\n";
    Reg8 reg;                     // 一个 8 位寄存器
    reg.byte = 0x0F;              // 写入 0000 1111
    printf("byte=0x0F → en=%u mode=%u irq=%u（低 4 位全部置位）\n",
           reg.bits.en, reg.bits.mode, reg.bits.irq);   // 预期 1, 3, 1
    reg.bits.mode = 0;            // 只清 mode 两位（bit1-2），其他位不受影响
    printf("清 mode 后 byte = 0x%02x（只剩 en 和 irq）\n\n", reg.byte);  // 预期 0x09

    // ========== 演示 5：真实网络栈的做法 —— 位掩码 ==========
    std::cout << "===== 演示 5：TCP 标志位 —— 掩码与移位（RFC 793） =====\n";
    unsigned char flags = 0;      // 一个字节装 TCP 头第 13 字节的 6 个标志位
    flags |= TCP_SYN;             // 置 SYN：0x00 | 0x02 = 0x02
    flags |= TCP_ACK;             // 再置 ACK：0x02 | 0x10 = 0x12 —— 这正是
                                  // TCP 三次握手"SYN-ACK 应答包"的真实标志组合
    printf("SYN|ACK 后 flags = 0x%02x（三次握手的应答包就是这两个位）\n", flags);
    // 判断某一位是否置位：掩码 & 之后非零即置位 —— 网络栈判标志全靠这一招
    if (flags & TCP_SYN) {
        std::cout << "检测到 SYN 位已置位（if (flags & TCP_SYN) 判断非零）\n";
    }
    // 清掉 SYN 位：flags &= ~TCP_SYN —— 取反掩码再与，只清这一个位
    flags &= ~TCP_SYN;
    printf("清 SYN 后 flags = 0x%02x（只剩 ACK；其他位原样保留）\n", flags);
    std::cout << "为什么不用位域？位域的位顺序/跨字节布局是实现定义的，"
              << "不同编译器可能不同；掩码+移位在任何平台行为一致\n";
    return 0;  // 正常退出
}

// ============================================================
// 运行结果与解析
//
// 编译命令（零警告通过）：
//   g++ -std=c++17 -Wall -Wextra -pedantic 02_共用体与位域.cpp -o /tmp/02_共用体与位域.bin
//
// 真实运行输出（原样粘贴）：
// ------------------------------------------------------------------
// ===== 演示 1：union 所有成员共享同一块内存 =====
// sizeof(union Value) = 8（= 最大成员 double 的 8 字节，而非 1+4+8=13）
// &v.c = 0x7ffca1f39308
// &v.i = 0x7ffca1f39308
// &v.d = 0x7ffca1f39308（三地址完全相同）
// 写入 d=3.14 后读 i（非活跃成员）: 1374389535（垃圾值，标准上未定义，仅演示）
// 
// ===== 演示 2：协议解析与类型双关 =====
// 按 uint32_t 直读（x86 小端）    = 0x04030201
// ntohl 转主机序后              = 0x01020304
// union 双关读 3.14f 位模式    = 0x4048f5c3
// memcpy 读 3.14f 位模式      = 0x4048f5c3
// 
// ===== 演示 3：位域打包标志位 =====
// sizeof(FlagByte) = 1；visible=1,dirty=1 → 字节 0x05
// locked=3（越界）→ 字节 0x07，locked 实际变成 1（高位被截断）
// 
// ===== 演示 4：寄存器访问（union 管字节、位域管位） =====
// byte=0x0F → en=1 mode=3 irq=1（低 4 位全部置位）
// 清 mode 后 byte = 0x09（只剩 en 和 irq）
// 
// ===== 演示 5：TCP 标志位 —— 掩码与移位（RFC 793） =====
// SYN|ACK 后 flags = 0x12（三次握手的应答包就是这两个位）
// 检测到 SYN 位已置位（if (flags & TCP_SYN) 判断非零）
// 清 SYN 后 flags = 0x10（只剩 ACK；其他位原样保留）
// 为什么不用位域？位域的位顺序/跨字节布局是实现定义的，不同编译器可能不同；
// 掩码+移位在任何平台行为一致
// ------------------------------------------------------------------
//
// 逐行解析：
// 1. 演示 1 第一行：sizeof(union Value)=8 印证"union 大小 = 最大成员"，
//    它不按成员之和（13 字节）分配，而是给最大成员腾地方 —— 代价是同一时刻
//    只能安全地使用一个成员。三行地址输出完全相同的 0x...2c：三个成员都从
//    同一地址开始，这就是"共享内存"的字面证据（绝对地址每次运行不同是 ASLR，
//    三者相等这一点永远不变）。
// 2. "写入 d=3.14 后读 i" 输出 1374389535：3.14 的 double 位模式是
//    0x40091EB851EB851F，x86 小端存放时最低 4 字节是 0x51EB851F，恰好等于
//    1374389535 —— 这个"垃圾值"其实是 double 的一部分位模式被当 int 解读。
//    它证明：读非活跃成员 = 同一块内存换一种类型看，结果无意义（标准 C++ 上
//    未定义），编译器不报错恰恰是最危险的地方。
// 3. 演示 2a：0x04030201 vs 0x01020304 —— 同一块内存，视角不同结果不同。
//    网络协议规定字节序为大端（先发高字节），x86 CPU 是小端（低字节存低地址），
//    所以直接按整数读会"倒过来"，必须用 ntohl 转 —— 这是每个网络程序员都踩过
//    的坑，也是 union"同一缓冲区多种解读"的第一个真实用途。
// 4. 演示 2b：union 双关与 memcpy 殊途同归，都得到 0x4048f5c3 —— 这是 3.14f 的
//    IEEE 754 单精度位模式（符号 0 + 指数 0x80 + 尾数），两行输出一致证明两种
//    写法读的是同一块内存。区别在合法性：memcpy 是标准允许的，union 双关在
//    标准 C++ 里未定义（C++20 的 std::bit_cast 才是正规替代），GCC 支持但移植
//    到严格编译器（如 MSVC 的某些优化路径）可能出问题。
// 5. 演示 3：0x05 = 二进制 0000 0101，bit0(visible) 与 bit2(dirty) 为 1 —— 三个
//    标志位确实挤进了 1 个字节，比 3 个 bool（各占 1 字节）省 2 字节；大量标志
//    位时（如文件权限、配置项）内存与传输开销差异显著。这里有一个实测发现：
//    位域的"声明类型"决定打包单元 —— 最初用 unsigned int 声明时 GCC 按 4 字节
//    分配，实测 sizeof(FlagByte)=4；改成 unsigned char 后才真正 1 字节打包
//    （sizeof=1）。第二行演示位域陷阱：给 1 位字段赋 3（二进制 11）只会保留
//    最低 1 位 → locked 变成 1，字节变 0x07；真实工程里"标志位赋值越界"就这样
//    无声无息地截断，要格外小心。
// 6. 演示 4：byte=0x0F（0000 1111）→ en=1、mode=3（bit1-2 = 11）、irq=1；
//    只清 mode 后 byte=0x09（0000 1001）—— 位域最大的工程价值：改某几位
//    不需要"读-改-写"整字节，编译器自动生成掩码运算；嵌入式寄存器操作、
//    驱动代码大量使用这个 union+位域组合（注意位顺序是实现定义的，跨编译器
//    移植时需验证；GCC 在 x86 上从 LSB 开始分配，实测如上）。
// 7. 演示 5：0x12 = 0001 0010，正是 SYN(bit1) + ACK(bit4)；SYN-ACK 是 TCP 三次
//    握手第二步的真实标志组合（服务器回应客户端的 SYN）。判断置位用
//    "flags & 掩码"非零测试，清位用 "flags &= ~掩码"，置位用 "flags |= 掩码"。
//    Linux 内核 tcp.h 正是用这组位掩码常量 + 位运算处理标志，而不是位域：
//    位域跨编译器布局不确定，掩码写法在任何架构/编译器下行为完全一致 ——
//    这是"教学代码"与"生产网络栈"之间最真实的差异。
// ============================================================
