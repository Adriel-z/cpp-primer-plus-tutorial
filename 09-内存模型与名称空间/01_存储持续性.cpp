// ============================================================================
// 文件名 : 01_存储持续性.cpp
// 知识点 : 《C++ Primer Plus》第 9 章「内存模型和名称空间」——
//          四种存储持续性（自动 / 静态 / 动态 / 线程）与内存布局
// 学习目标 :
//   1. 分清"存储持续性（生命周期）"与"作用域"与"链接性"三个概念
//   2. 用计数器证明：static 局部变量的初始化发生在"首次经过声明处"且仅一次
//   3. 用真实地址观察：栈向下增长、堆向上增长、静态数据在低地址
//   4. 通过 /proc/self/maps 观察真实的内存布局四段（代码段/数据段/堆/栈）
//   5. 体验 thread_local：每个线程拥有独立副本
// 编译运行 :
//   g++ -std=c++17 -Wall -Wextra -pedantic -pthread 01_存储持续性.cpp -o /tmp/01_存储持续性.bin
//   （注意 -pthread：本例用了 std::thread 演示线程存储持续性，
//     链接阶段需要 pthread 库，否则报 "undefined reference to pthread_*"）
// ============================================================================

#include <cstdio>      // std::fprintf / std::sscanf：初始化阶段打印用 C 风格函数，
                       // 避免依赖 iostream 的构造顺序（见下方"静态初始化顺序陷阱"注释）
#include <fstream>     // std::ifstream：读取 /proc/self/maps（Linux 进程内存映射表）
#include <iostream>    // std::cout / std::hex / std::dec：常规输出
#include <string>      // std::string：逐行读 maps
#include <thread>      // std::thread：演示线程存储持续性（需要 -pthread）

// ----------------------------------------------------------------------------
// 全局区（静态存储持续性，存储期 = 程序启动到程序结束）
// ----------------------------------------------------------------------------

// 全局变量：静态存储期 + 【外部链接】。其他 .cpp 文件里用 "extern int g_extern_data;"
// 声明后就能访问它——这正是第 9 章"链接性"的主角，02_名称空间与链接性.cpp 会细讲。
int g_extern_data = 100;

// static 全局变量：同样是静态存储期，但【内部链接】——只有本文件可见。
// 注意：static 关键字放在全局处改变的是"链接性"，不是"存储持续性"
// （它本来就是静态存储期）。这是初学者最常混淆的一点。
static int g_internal_data = 200;

// thread_local 变量：第四种存储持续性（C++11 引入）。
// 每个线程都有一份"独立副本"，各副本地址不同、互不影响；主线程在 main 开始前初始化。
thread_local int tls_counter = 0;

// ---- 下面三个全局量用来"证明"初始化时机 ----

int g_global_init_calls = 0;                       // 统计"全局动态初始化"执行了几次
int init_global() {
    ++g_global_init_calls;                         // 每次执行初始化器就 +1
    // 用 fprintf 而不是 cout：此刻发生在 main 之前、全局对象构造阶段，
    // 直接依赖 iostream 对象有初始化顺序风险（著名的"静态初始化顺序陷阱"，
    // 详见 README），教学上正好演示这个坑。
    std::fprintf(stdout, "  [init] 全局动态初始化执行了（在 main 之前！）\n");
    return 1000;
}
// 带函数调用的初始化 = 动态初始化：编译期算不出结果，必须留到程序启动时执行。
// 它发生在 main 开始之前（全局对象构造阶段），且整个程序生命周期内只执行一次。
int g_dynamic_global = init_global();

int g_static_local_init_calls = 0;                 // 统计 static 局部变量的初始化器执行次数
int init_static_local() {
    ++g_static_local_init_calls;                   // 每执行一次初始化器就 +1
    std::fprintf(stdout, "  [init] static 局部变量的初始化器执行了\n");
    return 7;
}

// ----------------------------------------------------------------------------
// 演示 1：static 局部变量 —— "首次经过声明处才初始化，且仅一次"
// ----------------------------------------------------------------------------

// static 局部变量：静态存储期 + 【无链接性】。它不随函数返回而销毁，
// 但只有声明它的函数能访问。初始化时机与全局变量不同：
// 不是程序启动时，而是"执行流第一次经过这条声明语句"时才初始化，之后不再初始化。
int static_local_next() {
    static int c = init_static_local();            // 关键行：仅第一次调用时执行初始化器
    return c++;                                    // 每次调用 +1，证明变量活过了函数返回
}

// 顺便观察 static 局部变量的"住所"：虽然声明在函数内部，
// 但它不在栈上，而在数据段（用 show_mapping 验证）。
const int* static_local_address() {
    static int s = 0;                              // 静态局部：地址在数据段，与栈无关
    return &s;
}

// ----------------------------------------------------------------------------
// 演示 2：栈向下增长 —— 递归函数每次调用压入的新栈帧地址越来越低
// ----------------------------------------------------------------------------

// x86-64 Linux（System V ABI）约定：栈从高地址向低地址增长。
// 每次函数调用压入一个新栈帧，自动变量就在帧内，所以地址逐帧递减。
// 栈默认上限 8 MiB（ulimit -s 8192，单位 KiB）——递归过深会栈溢出（Segmentation fault）。
void probe_stack(int depth) {
    int local = depth;                             // 自动变量：生命周期 = 本函数调用期间
    std::cout << "  深度 " << depth << " 的自动变量地址 = 0x"
              << std::hex << reinterpret_cast<unsigned long long>(&local)
              << std::dec << '\n';                 // hex 打印完立刻恢复 dec，避免影响后续输出
    if (depth > 0) {                               // 递归到底再逐层返回
        probe_stack(depth - 1);                    // 更深的调用 → 更新的栈帧 → 更低地址
    }
}

// ----------------------------------------------------------------------------
// 演示 3：堆向上增长 —— new 出来的对象地址逐个升高
// ----------------------------------------------------------------------------

// glibc 的小块分配走主分配区（main arena），在 [heap] 映射内用 brk 向上扩展；
// 超过约 128 KiB（MMAP_THRESHOLD 默认值）的分配改用 mmap，地址就不一定挨着堆了。
// x86-64 上 malloc 保证 16 字节对齐（alignof(std::max_align_t) == 16），
// 所以连续 new 的 int（4 字节）也会被垫到 0x20 间隔。
void probe_heap() {
    int* p1 = new int(1);                          // 动态存储期：从 new 到 delete
    int* p2 = new int(2);
    int* p3 = new int(3);
    std::cout << "  new 出来的 p1 地址 = 0x"
              << std::hex << reinterpret_cast<unsigned long long>(p1) << std::dec << '\n';
    std::cout << "  new 出来的 p2 地址 = 0x"
              << std::hex << reinterpret_cast<unsigned long long>(p2) << std::dec << '\n';
    std::cout << "  new 出来的 p3 地址 = 0x"
              << std::hex << reinterpret_cast<unsigned long long>(p3) << std::dec << '\n';
    // 正确做法：new/delete 成对出现。忘记 delete 就是内存泄漏——
    // 对象永远不析构，堆空间只借不还，进程内存持续增长（工程上用 valgrind/ASan 抓）。
    delete p1;
    delete p2;
    delete p3;
}

// ----------------------------------------------------------------------------
// 演示 4：内存布局四段 —— 用 /proc/self/maps 看"变量到底住在哪段"
// ----------------------------------------------------------------------------

// 一个普通函数，取它的地址代表"代码段"（注意：不能取 &main，
// 标准禁止对 main 取地址，g++ -pedantic 会报警告）。
void some_function() {}

// 在 /proc/self/maps 里找到包含地址 p 的那一行映射并打印。
// maps 每行格式：起始地址-结束地址 权限 偏移 设备号 inode 路径
// 权限串 4 位：r=读 w=写 x=执行 p=私有映射（s=共享）。
void show_mapping(const char* label, const void* p) {
    unsigned long long addr = reinterpret_cast<unsigned long long>(p);
    std::ifstream in("/proc/self/maps");           // Linux 特有接口；非 Linux 平台会打开失败
    if (!in) {
        std::cout << label << " @ 0x" << std::hex << addr << std::dec
                  << " （当前平台无 /proc/self/maps，跳过）\n";
        return;
    }
    std::string line;
    bool found = false;
    while (std::getline(in, line)) {               // 逐行扫描映射表
        unsigned long long start = 0, end = 0;
        char perms[8] = {0};
        // 解析"起-止 权限"三段；现代内核 maps 首行有表头，sscanf 匹配失败会自动跳过
        if (std::sscanf(line.c_str(), "%llx-%llx %7s", &start, &end, perms) == 3) {
            if (addr >= start && addr < end) {     // 命中包含该地址的映射
                std::cout << label << " @ 0x" << std::hex << addr << std::dec
                          << " 住在: " << line << '\n';
                found = true;
                break;
            }
        }
    }
    if (!found) {
        std::cout << label << " @ 0x" << std::hex << addr << std::dec
                  << " 未在 maps 中找到\n";
    }
}

// ----------------------------------------------------------------------------
// 演示 5：线程存储持续性 —— 每个线程一份独立副本
// ----------------------------------------------------------------------------

// 线程函数：把参数写进 thread_local 变量。因为 tls_counter 是线程存储期，
// 每个线程写的是"自己的副本"，互不干扰。
void tls_task(int value) {
    tls_counter = value;                           // 只影响本线程的副本
    std::cout << "  线程函数: tls_counter = " << tls_counter
              << " @ 0x" << std::hex
              << reinterpret_cast<unsigned long long>(&tls_counter)
              << std::dec << '\n';
}

// ----------------------------------------------------------------------------
// main：把上面的演示串起来
// ----------------------------------------------------------------------------

int main() {
    // ---- 0) 全局动态初始化时机：下面这行输出之前，init_global() 已经打印过了 ----
    std::cout << "main() 开始\n";
    std::cout << "g_dynamic_global = " << g_dynamic_global
              << "，g_global_init_calls = " << g_global_init_calls
              << "（全局初始化器只在 main 前执行了 1 次）\n\n";

    // ---- 1) static 局部变量：首次经过声明处才初始化，仅一次 ----
    std::cout << "[演示 1] static 局部变量的初始化时机\n";
    std::cout << "  调用 static_local_next() 之前，初始化器已执行 "
              << g_static_local_init_calls << " 次\n";
    for (int i = 0; i < 5; ++i) {                  // 连续调用 5 次
        int v = static_local_next();               // 先取返回值再输出，避免初始化打印插进本行
        std::cout << "  第 " << i + 1 << " 次调用 static_local_next() 返回 " << v << '\n';
    }
    std::cout << "  5 次调用之后，初始化器总共只执行了 "
              << g_static_local_init_calls << " 次 —— 证明初始化仅发生一次\n";
    show_mapping("  static 局部变量 s", static_local_address());   // 住在数据段，不在栈上
    std::cout << '\n';

    // ---- 2) 栈向下增长 ----
    std::cout << "[演示 2] 栈向下增长（地址从高到低）\n";
    probe_stack(3);
    std::cout << '\n';

    // ---- 3) 堆向上增长 ----
    std::cout << "[演示 3] 堆向上增长（地址从低到高）\n";
    probe_heap();
    std::cout << '\n';

    // ---- 4) 内存布局四段：自动/静态/动态/代码 各自住在哪 ----
    std::cout << "[演示 4] 内存布局四段（/proc/self/maps 实测）\n";
    int auto_var = 0;                              // 自动变量：在栈上
    int* heap_var = new int(4);                    // 动态变量：在堆上
    std::cout << "  整体观察：代码 < 静态数据 < 堆 < 栈（低地址 → 高地址）\n";
    show_mapping("  代码段", reinterpret_cast<void*>(&some_function));
    show_mapping("  全局变量(外部链接)", &g_extern_data);
    // static 全局变量：存储持续性同"全局变量"（都是静态存储期），
    // 区别只在链接性——static 版是内部链接，别的 .cpp 文件看不见它
    // （02_名称空间与链接性.cpp 里会用真实编译错误演示这一点）。
    std::cout << "  static 全局变量 g_internal_data = " << g_internal_data << '\n';
    show_mapping("  static 全局(内部链接)", &g_internal_data);
    show_mapping("  堆", heap_var);
    show_mapping("  栈", &auto_var);
    delete heap_var;                               // 用完了立刻归还，不留泄漏
    std::cout << '\n';

    // ---- 5) 线程存储持续性 ----
    std::cout << "[演示 5] 线程存储持续性（thread_local）\n";
    tls_counter = 999;                             // 主线程给"自己的副本"赋值
    std::thread t1(tls_task, 1);                   // 两个线程各写各的副本
    std::thread t2(tls_task, 2);
    t1.join();                                     // join：等线程结束（阻塞直到线程返回）
    t2.join();
    std::cout << "  主线程 tls_counter = " << tls_counter
              << "（其他线程没动到它 —— 三个副本地址各不相同）\n";

    return 0;
}

// ============================================================================
// 运行结果与解析（真实编译运行输出，2026-08 于 Ubuntu 26.04 / g++ 15.2 / x86-64）
// 编译：g++ -std=c++17 -Wall -Wextra -pedantic -pthread 01_存储持续性.cpp -o /tmp/01_存储持续性.bin
//   （零警告）
// 运行输出（每次运行因 ASLR 地址会变，但规律不变）：
// ----------------------------------------------------------------------------
//   [init] 全局动态初始化执行了（在 main 之前！）
// main() 开始
// g_dynamic_global = 1000，g_global_init_calls = 1（全局初始化器只在 main 前执行了 1 次）
//
// [演示 1] static 局部变量的初始化时机
//   调用 static_local_next() 之前，初始化器已执行 0 次
//   [init] static 局部变量的初始化器执行了
//   第 1 次调用 static_local_next() 返回 7
//   第 2 次调用 static_local_next() 返回 8
//   第 3 次调用 static_local_next() 返回 9
//   第 4 次调用 static_local_next() 返回 10
//   第 5 次调用 static_local_next() 返回 11
//   5 次调用之后，初始化器总共只执行了 1 次 —— 证明初始化仅发生一次
//   static 局部变量 s @ 0x580d009851b0 住在: 580d00985000-580d00986000 rw-p 00007000 00:2e 1756                       /tmp/01_存储持续性.bin
//
// [演示 2] 栈向下增长（地址从高到低）
//   深度 3 的自动变量地址 = 0x7ffd015864a4
//   深度 2 的自动变量地址 = 0x7ffd01586474
//   深度 1 的自动变量地址 = 0x7ffd01586444
//   深度 0 的自动变量地址 = 0x7ffd01586414
//
// [演示 3] 堆向上增长（地址从低到高）
//   new 出来的 p1 地址 = 0x580d29253210
//   new 出来的 p2 地址 = 0x580d29253230
//   new 出来的 p3 地址 = 0x580d29253250
//
// [演示 4] 内存布局四段（/proc/self/maps 实测）
//   整体观察：代码 < 静态数据 < 堆 < 栈（低地址 → 高地址）
//   代码段 @ 0x580d0097f80f 住在: 580d0097f000-580d00982000 r-xp 00002000 00:2e 1756                       /tmp/01_存储持续性.bin
//   全局变量(外部链接) @ 0x580d00985010 住在: 580d00985000-580d00986000 rw-p 00007000 00:2e 1756                       /tmp/01_存储持续性.bin
//   static 全局变量 g_internal_data = 200
//   static 全局(内部链接) @ 0x580d00985014 住在: 580d00985000-580d00986000 rw-p 00007000 00:2e 1756                       /tmp/01_存储持续性.bin
//   堆 @ 0x580d29253250 住在: 580d29240000-580d29273000 rw-p 00000000 00:00 0                          [heap]
//   栈 @ 0x7ffd015864c0 住在: 7ffd01567000-7ffd01588000 rw-p 00000000 00:00 0                          [stack]
//
// [演示 5] 线程存储持续性（thread_local）
//   线程函数: tls_counter = 1 @ 0x72c7eddff6bc
//   线程函数: tls_counter = 2 @ 0x72c7ed5fe6bc
//   主线程 tls_counter = 999（其他线程没动到它 —— 三个副本地址各不相同）
// ----------------------------------------------------------------------------
// 逐行解析：
//   1. "[init] 全局动态初始化执行了（在 main 之前！）" 出现在 "main() 开始" 之前，
//      证明带函数调用的全局初始化发生在 main 之前的全局构造阶段；且 g_global_init_calls
//      始终为 1，说明整个程序只初始化一次。
//   2. 调用 static_local_next() 之前初始化器执行 0 次 → 证明 static 局部变量
//      "不是程序启动时初始化"，而是等第一次执行流经过声明语句；
//      5 次调用后计数器仍是 1 → 证明"仅一次"。返回值 7,8,9,10,11 证明变量
//      跨函数调用存活（存储期是静态的），而初始化只做一次。
//   3. 栈地址逐层递减（深度 3 > 2 > 1 > 0），每层约差 0x30 字节（帧大小），
//      证明 x86-64 栈向低地址增长。
//   4. new 出的 p1<p2<p3，每两个差 0x20（16 字节对齐下 int 被垫宽），
//      证明堆向高地址增长。
//   5. show_mapping 输出：代码段 r-xp（可读可执行，不可写）、静态数据段 rw-p
//      （可读可写）、堆 [heap]、栈 [stack]；且地址关系 代码 < 数据 < 堆 < 栈，
//      印证教科书四段模型。static 局部变量也落在 rw-p 数据段，而非栈。
//   6. 两个线程打印的 tls_counter 地址不同、值各自独立（1 和 2），
//      主线程副本仍是 999 —— 线程存储持续性 = 每线程一份。
// ============================================================================
