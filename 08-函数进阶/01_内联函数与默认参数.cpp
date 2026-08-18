// ============================================================================
// 文件名 : 01_内联函数与默认参数.cpp
// 知识点 : 《C++ Primer Plus（第6版）》第 8 章「函数探幽」
//          —— 内联函数（inline）与默认参数
// 学习目标 :
//   1. 理解 inline 的真实含义：它只是"请求"编译期展开、减少调用开销，
//      编译器可以忽略这个请求（例如取地址、递归、函数体过大时）
//   2. 理解内联函数与宏的本质区别：类型安全、参数只求值一次
//   3. 掌握默认参数的三条规则：从右到左连续、只在声明处写默认值、
//      默认参数与重载混用可能产生歧义
// 编译运行 :
//   g++ -std=c++17 -Wall -Wextra -pedantic 01_内联函数与默认参数.cpp -o /tmp/01_内联函数与默认参数.bin
//   /tmp/01_内联函数与默认参数.bin
// ============================================================================

#include <chrono>   // std::chrono::steady_clock：高精度时钟，用于真实性能测量
#include <cstdint>  // std::uintptr_t：足够容纳指针的无符号整数类型
#include <iomanip>  // std::hex / std::dec：切换整数的十六进制/十进制输出
#include <iostream> // std::cout / std::endl

// ---------------------------------------------------------------------------
// ① 宏的三大缺陷 —— 正是这些缺陷逼出了内联函数
// ---------------------------------------------------------------------------
// 经典"看起来对"的宏：没加括号，展开时会被运算符优先级坑
#define SQUARE_BROKEN(x) x * x
// 加了括号的宏：正确性更好，但仍然存在"多次求值"与"无类型检查"问题
#define SQUARE_MACRO(x) ((x) * (x))
// 无类型检查的宏：const char* 和 int 相加竟然能编译通过（见 main 中演示）
#define ADD_MACRO(a, b) ((a) + (b))

// 真正的内联函数：请求编译器在调用点展开函数体（省去调用开销）
inline int squareInline(int x) { return x * x; }
// 带类型检查的函数：参数必须是 int，传 const char* 会直接编译报错
inline int addInts(int a, int b) { return a + b; }

// __attribute__((noinline)) 是 GCC 扩展：明确禁止编译器内联这个函数，
// 用它做性能对照实验，才能把"调用开销"这个变量单独测出来
// （注意：inline 是"请求"，noinline 是"命令"，两者恰好相反）
__attribute__((noinline)) int addSlow(int a, int b) { return a + b; }
// 请求内联的加法函数：-O2 下会被展开，见性能测量
inline int addFast(int a, int b) { return a + b; }

// ---------------------------------------------------------------------------
// ② 带副作用的"计数器"函数 —— 用于演示宏的"多次求值"缺陷
// ---------------------------------------------------------------------------
int g_counter = 0;               // 全局计数器，初始为 0
int nextVal() { return ++g_counter; }  // 每次调用：先自增再返回（副作用）

// ---------------------------------------------------------------------------
// ③ 默认参数：默认值【只写在声明处】，定义处不得重复写
// ---------------------------------------------------------------------------
// 声明：level 默认 1，withTs 默认 true。
// 工程实践中这行通常放在头文件里，所有调用者都"看得到"默认值
void logMsg(const char* msg, int level = 1, bool withTs = true);

// 定义处：只写参数名，不写默认值。
// 如果这里再写 "int level = 1"，会报编译错误：
//   error: default argument given for parameter 2 of 'void logMsg(const char*, int, bool)'
void logMsg(const char* msg, int level, bool withTs) {
    // 三元运算符：withTs 为 true 时输出"（含时间戳）"，否则输出"（不含时间戳）"
    std::cout << "[级别 " << level << "] " << msg
              << (withTs ? "（含时间戳）" : "（不含时间戳）") << "\n";
}

// ---------------------------------------------------------------------------
// 主函数：把上面四个知识点逐个演示
// ---------------------------------------------------------------------------
int main() {
    // ========== 演示 1：宏的括号陷阱（运算符优先级） ==========
    std::cout << "========== 1. 宏的括号陷阱 ==========\n";
    // SQUARE_BROKEN(1+2) 被预处理器原样展开为 1 + 2 * 1 + 2，
    // 乘法的优先级高于加法，结果是 1+2+2 = 5，而不是 (1+2)^2 = 9
    std::cout << "SQUARE_BROKEN(1+2) = " << SQUARE_BROKEN(1 + 2) << "  ← 期望 9，实际 5\n";
    // 加了括号的版本展开为 ((1+2)*(1+2))，结果正确
    std::cout << "SQUARE_MACRO(1+2)  = " << SQUARE_MACRO(1 + 2) << "  ← 加括号后正确 = 9\n";
    // 对比内联函数：参数按函数调用规则先求值再传参，1+2 → 3，3*3 = 9，不存在优先级问题
    std::cout << "squareInline(1+2)  = " << squareInline(1 + 2) << "  ← 函数没有展开问题 = 9\n";

    // ========== 演示 2：宏的多次求值（副作用被放大） ==========
    std::cout << "\n========== 2. 宏的多次求值 ==========\n";
    // SQUARE_MACRO(nextVal()) 展开为 ((nextVal()) * (nextVal()))：
    // nextVal() 被调用两次，第一次返回 1、第二次返回 2，乘积 1*2 = 2
    // （C++17 起两个调用"顺序不确定"，但乘积恒为 2，可复现）
    g_counter = 0;                                   // 计数器归零，保证可复现
    int r1 = SQUARE_MACRO(nextVal());                // 宏：参数被求值 2 次！
    std::cout << "SQUARE_MACRO(nextVal()) = " << r1
              << "，nextVal 被调用次数 = " << g_counter << "  ← 宏对参数求值 2 次\n";
    // 内联函数：参数先求值一次（nextVal() 返回 1），再算 1*1 = 1
    g_counter = 0;                                   // 再次归零
    int r2 = squareInline(nextVal());                // 函数：参数只求值 1 次
    std::cout << "squareInline(nextVal()) = " << r2
              << "，nextVal 被调用次数 = " << g_counter << "  ← 函数对参数只求值 1 次\n";

    // ========== 演示 3：宏没有类型检查，函数有 ==========
    std::cout << "\n========== 3. 类型安全 ==========\n";
    const char* p = "hello";                         // C 风格字符串字面量退化为 const char*
    // 宏把 const char* 与 int 相加：展开为 ((p) + (5))，是合法的"指针 + 整数"运算，
    // 编译器照单全收 —— 宏根本不知道自己在算什么类型
    const char* q = ADD_MACRO(p, 5);                 // 类型被静默接受，无任何检查
    std::cout << "ADD_MACRO(p, 5) 编译通过：p + 5 = " << static_cast<const void*>(q)
              << "  ← 宏无类型检查，指针+整数被静默接受\n";
    // 对比：addInts(p, 5) 会编译失败（const char* 不能隐式转换为 int），
    // 真实报错信息见文件末尾"运行结果与解析"中的 g++ -fsyntax-only 验证
    std::cout << "addInts(p, 5) 会编译报错（类型不匹配），宏则不会 —— 见文末验证\n";

    // ========== 演示 4：inline 只是"请求"，取地址时编译器必须生成实体副本 ==========
    std::cout << "\n========== 4. inline 是请求，不是命令 ==========\n";
    // 对内联函数取地址（&addFast）构成"ODR 使用"：地址必须真实存在，
    // 因此编译器无法只保留内联展开，必须额外生成一份实体（非内联）副本
    int (*fp)(int, int) = &addFast;                  // fp 是函数指针，指向 addFast
    // 把函数指针地址转成无符号整数打印（reinterpret_cast 转 uintptr_t 是实现定义但允许的）
    std::cout << "&addFast = 0x" << std::hex << reinterpret_cast<std::uintptr_t>(fp)
              << std::dec << "  ← 地址存在，说明生成了实体副本\n";
    // 用 nm 查看符号表可看到 _Z7addFastii（addFast 的修饰名），证明实体代码确实存在
    std::cout << "（nm 符号表证据见文件末尾【运行结果与解析】一节）\n";

    // ========== 演示 5：真实性能测量 —— 调用开销 vs 内联展开 ==========
    // 注意：本文件按规格书的固定命令编译（未加 -O 优化选项，即 -O0）。
    // GCC 在 -O0 下【不执行任何内联】，inline 请求被完全忽略 ——
    // 这正是"编译器可以忽略 inline"的直接证据，两个循环都会真实调用函数。
    // 文末补充实验：用 -O2 重新编译运行，内联生效并进一步向量化，速度差约 2 倍。
    std::cout << "\n========== 5. 真实性能测量（1 亿次调用） ==========\n";
    constexpr long long N = 100'000'000;             // 1 亿次迭代（' 是 C++14 起允许的数字分隔符）
    long long sum = 0;                               // 累加器：结果会被打印，编译器无法删掉循环
    auto t0 = std::chrono::steady_clock::now();      // 记录起点
    // 对照实验 A：调用 noinline 函数 —— 每次迭代都真实发生一次函数调用
    // （参数 i & 0xFFFF 随 i 变化，编译器无法把调用提出循环）
    for (long long i = 0; i < N; ++i) {
        sum += addSlow(static_cast<int>(i & 0xFFFF), 2);
    }
    auto t1 = std::chrono::steady_clock::now();      // 记录 A 结束
    // 对照实验 B：调用 inline 函数 —— 是否被展开完全取决于优化级别：
    // -O0 下照常调用（本次规格命令的实测），-O2 下展开为 i+2 并可向量化
    for (long long i = 0; i < N; ++i) {
        sum += addFast(static_cast<int>(i & 0xFFFF), 2);
    }
    auto t2 = std::chrono::steady_clock::now();      // 记录 B 结束
    // duration<double, milli>：把两次时钟差换算成毫秒（double 保留小数）
    double msSlow = std::chrono::duration<double, std::milli>(t1 - t0).count();
    double msFast = std::chrono::duration<double, std::milli>(t2 - t1).count();
    std::cout << "addSlow（noinline，真实调用）: " << msSlow << " ms\n";
    std::cout << "addFast（inline）            : " << msFast << " ms\n";
    // 提速倍数取决于编译选项：本次 -O0 编译 ≈1 倍（inline 被忽略），
    // 文末 -O2 补充实验 ≈2 倍（展开 + 常量传播，见反汇编：main 中 addFast 的 call 数为 0）
    std::cout << "提速 " << (msSlow / msFast) << " 倍 ← 收益随优化级别变化，见文末补充实验\n";
    std::cout << "校验 sum = " << sum << "（两个循环结果一致，测量公平）\n";

    // ========== 演示 6：默认参数 ==========
    std::cout << "\n========== 6. 默认参数 ==========\n";
    logMsg("系统启动");           // 只传 msg：level=1、withTs=true 全部用默认值
    logMsg("配置加载", 2);        // 传 msg、level：withTs 用默认值 true
    logMsg("调试详情", 3, false); // 三个参数全传：默认值被覆盖
    // 默认参数只能"从右往左"省略：不能写成 logMsg("x", , false) 跳过中间的 level
    std::cout << "logMsg(\"系统启动\") 只传 1 个参数，其余用默认值 → 见上面输出\n";

    return 0; // 主函数返回 0：向操作系统报告"程序正常结束"
}
// ============================================================================
// 运行结果与解析（全部为真实编译运行所得，原样粘贴）：
//
// 【0】编译（规格书固定命令，未加 -O 选项 = -O0）：
//   $ g++ -std=c++17 -Wall -Wextra -pedantic 01_内联函数与默认参数.cpp -o /tmp/01_内联函数与默认参数.bin
//   退出码 0，stderr 无任何输出 —— 零警告通过。
//
// 【1】运行（-O0 编译产物）：
//   ========== 1. 宏的括号陷阱 ==========
//   SQUARE_BROKEN(1+2) = 5  ← 期望 9，实际 5
//   SQUARE_MACRO(1+2)  = 9  ← 加括号后正确 = 9
//   squareInline(1+2)  = 9  ← 函数没有展开问题 = 9
//   ========== 2. 宏的多次求值 ==========
//   SQUARE_MACRO(nextVal()) = 2，nextVal 被调用次数 = 2  ← 宏对参数求值 2 次
//   squareInline(nextVal()) = 1，nextVal 被调用次数 = 1  ← 函数对参数只求值 1 次
//   ========== 3. 类型安全 ==========
//   ADD_MACRO(p, 5) 编译通过：p + 5 = 0x6099dad2220d  ← 宏无类型检查，指针+整数被静默接受
//   addInts(p, 5) 会编译报错（类型不匹配），宏则不会 —— 见文末验证
//   ========== 4. inline 是请求，不是命令 ==========
//   &addFast = 0x6099dad21aef  ← 地址存在，说明生成了实体副本
//   （nm 符号表证据见文件末尾【运行结果与解析】一节）
//   ========== 5. 真实性能测量（1 亿次调用） ==========
//   addSlow（noinline，真实调用）: 294.425 ms
//   addFast（inline）            : 301.623 ms
//   提速 0.976136 倍 ← 收益随优化级别变化，见文末补充实验
//   校验 sum = 6553442886400（两个循环结果一致，测量公平）
//   ========== 6. 默认参数 ==========
//   [级别 1] 系统启动（含时间戳）
//   [级别 2] 配置加载（含时间戳）
//   [级别 3] 调试详情（不含时间戳）
//   logMsg("系统启动") 只传 1 个参数，其余用默认值 → 见上面输出
//
//   逐行解析：
//   · 第 1 段：SQUARE_BROKEN(1+2) 被预处理器原样展开为 1+2*1+2 = 5，
//     印证"宏是文本替换，不做表达式求值，括号必须自己加"；内联函数按
//     函数调用语义先算 1+2=3 再平方得 9，不存在展开问题。
//   · 第 2 段：SQUARE_MACRO(nextVal()) 展开为 ((nextVal())*(nextVal()))，
//     nextVal() 被调用 2 次（第一次返回 1、第二次返回 2，乘积 2，计数器=2）；
//     squareInline(nextVal()) 参数只求值 1 次（返回 1，平方 1，计数器=1）。
//     印证"宏对参数多次求值 → 副作用被放大"；这也是标准库用 inline 函数
//     而非宏实现 min/max 的原因之一。
//   · 第 3 段：ADD_MACRO(p, 5) 把 const char* 与 int 相加 = 指针运算，
//     编译器照单全收 —— 宏没有类型系统。等价函数 addInts(p, 5) 的
//     真实编译错误见下方【证据 C】。
//   · 第 4 段：对内联函数取地址构成 ODR 使用，地址必须存在，
//     编译器被迫生成实体副本 —— inline 只是"请求"，编译器可忽略/妥协。
//   · 第 5 段：这是本文件最关键的实测。-O0（无优化）下两个循环都是
//     294~302 ms，提速 0.98 倍 ≈ 1 倍 —— GCC 在 -O0 下【完全不内联】，
//     inline 请求被彻底忽略。这正是"inline 只是请求、编译器可以忽略"的
//     铁证。开启 -O2 后结果完全不同，见下方【补充实验】。
//   · 第 6 段：默认参数从右到左省略：只传 1 个参数时 level=1、withTs=true
//     自动生效；传 2 个时 withTs 仍用默认值；传 3 个时全部覆盖。
//
// 【2】证据 A —— 符号表（-O0 产物）：$ nm /tmp/01_内联函数与默认参数.bin | grep -E 'addFast|addSlow|squareInline|logMsg'
//   0000000000001adc W _Z12squareInlinei
//   0000000000001280 T _Z6logMsgPKcib
//   0000000000001aef W _Z7addFastii
//   0000000000001249 T _Z7addSlowii
//   解析：W = 弱符号（weak）。addFast、squareInline 都是"因取地址被 ODR
//   使用"而生成的实体副本，用弱符号链接以避免多份定义冲突；addSlow 是
//   普通强符号 T。这就是"编译器必须为被取地址的 inline 函数生成实体代码"
//   的符号级证据。
//
// 【3】证据 B —— 反汇编（-O0 产物）：$ objdump -d ... | grep call
//   main 中 "call _Z7addFastii" 次数 = 1， "call _Z7addSlowii" 次数 = 1
//   解析：-O0 下连 inline 函数的调用点都保留真实 call 指令 —— 编译器
//   忽略 inline 请求的指令级证据。
//
// 【4】证据 C —— 宏无类型检查（-fsyntax-only 只查语法/类型不产出二进制）：
//   $ echo 'inline int addInts(int a, int b){return a+b;} int main(){addInts("hello", 5);}' | g++ -x c++ -fsyntax-only -std=c++17 -
//   <stdin>: In function 'int main()':
//   <stdin>:1:66: error: invalid conversion from 'const char*' to 'int' [-fpermissive]
//   <stdin>:1:24: note: initializing argument 1 of 'int addInts(int, int)'
//   解析：函数参数有类型约束，const char* 传不进 int 参数；宏则没有这道
//   防线（见运行输出第 3 段）。这就是"inline 比宏类型安全"的编译期证据。
//
// 【5】证据 D —— 默认参数与重载的歧义：
//   $ echo 'void draw(int x){} void draw(int x, int y = 0){} int main(){draw(5);}' | g++ -x c++ -fsyntax-only -std=c++17 -
//   <stdin>: In function 'int main()':
//   <stdin>:1:65: error: call of overloaded 'draw(int)' is ambiguous
//   <stdin>:1:65: note: there are 2 candidates
//   <stdin>:1:6: note: candidate 1: 'void draw(int)'
//   <stdin>:1:25: note: candidate 2: 'void draw(int, int)'
//   解析：draw(5) 既能精确匹配 draw(int)，也能用默认参数匹配 draw(int,int)，
//   两个候选的匹配等级相同，重载决议无法区分 → 编译错误。工程上应避免
//   让"带默认参数的函数"与"更少参数的函数"同时存在。
//
// 【6】证据 E —— 默认值重复写在定义处的错误：
//   $ echo 'void f(int a, int b = 2); void f(int a, int b = 2){} int main(){f(1);}' | g++ -x c++ -fsyntax-only -std=c++17 -
//   <stdin>:1:32: error: default argument given for parameter 2 of 'void f(int, int)' [-fpermissive]
//   <stdin>:1:6: note: previous specification in 'void f(int, int)' here
//   解析：默认值只能出现一次（通常在声明/头文件里），定义处重复写就是
//   编译错误 —— 印证"只在声明处写默认值"。
//
// 【7】补充实验 —— -O2 下 inline 才真正生效：
//   $ g++ -std=c++17 -O2 -Wall -Wextra -pedantic 01_内联函数与默认参数.cpp -o /tmp/01_O2.bin
//   $ /tmp/01_O2.bin（性能段）
//   ========== 5. 真实性能测量（1 亿次调用） ==========
//   addSlow（noinline，真实调用）: 295.703 ms
//   addFast（inline）            : 100.49 ms
//   提速 2.9426 倍 ← 收益随优化级别变化，见文末补充实验
//   校验 sum = 6553442886400（两个循环结果一致，测量公平）
//   $ nm /tmp/01_O2.bin | grep -E 'addFast|addSlow'
//   00000000000017a0 W _Z7addFastii
//   00000000000016a0 T _Z7addSlowii
//   $ objdump -d /tmp/01_O2.bin（统计 main 中的 call）
//   call _Z7addFastii 次数 = 0，call _Z7addSlowii 次数 = 1
//   解析：-O2 下 addFast 在 main 中【一个调用点都没有】——函数体被展开
//   进循环（且常量传播后变成简单加法），1 亿次从 295.7 ms 降到 100.5 ms，
//   提速 2.94 倍；addSlow 因 noinline 属性仍保留真实调用。符号表里 addFast
//   的 W 符号还在 —— 那是取地址产生的副本，与调用点的展开互不影响。
//   结论：inline 的正确使用姿势是"小函数 + 开启优化"；把性能希望寄托在
//   inline 上却不开优化，等于没有写。
// ============================================================================
