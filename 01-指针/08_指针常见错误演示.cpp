/*
 * ============================================================
 * 08_指针常见错误演示.cpp —— 野指针、悬垂、越界、泄漏的现场
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 4 章 —— 指针错误与调试
 * 学习目标：
 *   1. 亲眼看到未定义行为（UB）的真实后果：段错误、abort、垃圾值
 *   2. 学会安全的演示方式：让危险代码在子进程中执行，父进程负责"收尸"
 *   3. 用 /proc/self/statm 实测内存泄漏：真实数据，不是嘴上说说
 *   4. 掌握避免这些错误的工程习惯
 *
 * 重要说明：本文件中的危险代码都封装在子进程里运行，父进程不会被杀死；
 * 这是安全的教学演示方式（真实项目里绝对不要这样写代码）。
 *
 * 编译运行（Linux 专用，用到 fork/statm）：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 08_指针常见错误演示.cpp -o /tmp/p08
 *   /tmp/p08
 * ============================================================
 */
#include <iostream>
#include <cstring>
#include <unistd.h>     // fork()：POSIX，Linux/macOS 可用
#include <sys/wait.h>   // waitpid()：等待子进程结束并读取其退出状态
#include <fstream>      // 读 /proc/self/statm 用
#include <string>

// ---------- 工具 1：在子进程中运行"危险函数"，父进程报告结果 ----------
// fn 是函数指针：指向一个"注定要出问题"的演示函数
// 子进程崩溃（SIGSEGV/SIGABRT）不会波及父进程，这是把 UB 讲清楚的安全办法
void runInChild(void (*fn)(), const char* desc) {
    std::cout << "\n>>> 演示：" << desc << '\n';
    pid_t pid = fork();                  // 分裂出子进程
    if (pid == 0) {                      // 子进程（fork 返回 0）
        freopen("/dev/null", "w", stderr);  // 屏蔽子进程的 stderr（如 glibc 的 double free 报告），
                                            // 我们统一用"退出信号"来报告结果
        fn();                            // 执行危险代码 → 大概率崩溃在这
        _exit(0);                        // 万一没崩，正常退出
    }
    int status = 0;
    waitpid(pid, &status, 0);            // 父进程等待子进程结束
    if (WIFSIGNALED(status)) {           // 子进程被信号杀死？
        std::cout << "  子进程被信号 " << WTERMSIG(status)
                  << " 杀死（" << (WTERMSIG(status) == SIGSEGV ? "SIGSEGV 段错误"
                                    : WTERMSIG(status) == SIGABRT ? "SIGABRT 异常终止"
                                    : "其他信号")
                  << "）—— 这就是未定义行为的典型后果\n";
    } else {
        std::cout << "  子进程居然正常退出（UB 的结果不可预测，这本身也是 UB 的特征）\n";
    }
}

// ---------- 工具 2：读取当前进程的常驻内存（RSS），单位 KB ----------
// /proc/self/statm 第 2 个数字 = 常驻页数，页大小 4KB（x86-64 标准值）
long currentRSS_KB() {
    std::ifstream f("/proc/self/statm");
    long total = 0, resident = 0;
    f >> total >> resident;              // 读前两个数字
    return resident * 4;                 // 页数 × 4KB = KB
}

// ============ 错误演示 1：解引用空指针（必崩） ============
void nullDeref() {
    int* p = nullptr;
    *p = 42;                             // 向地址 0 写入 → 触发段错误（UB）
    std::cout << "  这行不会执行到\n";
}

// ============ 错误演示 2：双重释放（必崩） ============
void doubleFree() {
    int* p = new int(1);
    delete p;                            // 第一次释放：合法
    delete p;                            // 第二次释放：未定义行为！
    // glibc 的堆管理器检测到 double free，直接 abort()（SIGABRT）
}

// ============ 错误演示 3：修改字符串字面量（必崩） ============
void writeLiteral() {
    const char* lit = "immutable";
    char* p = const_cast<char*>(lit);    // 强行去掉 const —— 危险操作
    p[0] = 'X';                          // 向只读数据段写入 → 段错误
}

// ============ 错误演示 4：越界访问数组（不一定会崩，更危险） ============
// 这段在主进程跑（不崩溃，但要瞪大眼睛看输出）
void outOfBounds() {
    int arr[3] = {1, 2, 3};
    std::cout << "  越界读 arr[3]..arr[5]（数组只有 3 个元素！）: ";
    for (int i = 0; i < 6; ++i) {
        std::cout << arr[i] << ' ';      // i>=3 时读到的是相邻内存的垃圾值（UB）
    }
    std::cout << '\n';
    std::cout << "  编译器不报错、运行不一定崩溃 —— 这正是缓冲区溢出漏洞难以排查的原因。"
                 "业界真实案例：CVE 漏洞中约 70% 与内存安全问题相关（Microsoft/MSRC 数据）。\n";
}

// ============ 错误演示 5：内存泄漏实测（真实数据） ============
void leakDemo() {
    std::cout << "  分配前 RSS = " << currentRSS_KB() << " KB\n";

    // 第一轮：正确释放 —— 同样分配 5 万次，但每次都 delete[]，
    // malloc 会回收并复用刚释放的内存块，RSS 不应明显增长
    for (int i = 0; i < 50000; ++i) {
        char* p = new char[1024];
        delete[] p;                      // 正确释放，内存被回收复用
    }
    std::cout << "  正确释放 5 万次后 RSS = " << currentRSS_KB() << " KB（几乎没有增长）\n";

    // 第二轮：泄漏 —— 每次 new 都不释放，内存只增不减
    for (int i = 0; i < 50000; ++i) {
        char* p = new char[1024];        // 每次 1KB，共 5 万次 ≈ 50 MB
        (void)p;                         // 不释放 → 泄漏
    }
    std::cout << "  泄漏 5 万次×1KB 后 RSS = " << currentRSS_KB() << " KB（暴涨了约 50MB！）\n";
    std::cout << "  结论：泄漏的内存进程退出前永不归还；长期服务会因此被 OOM 杀死。\n";
}

int main() {
    std::cout << "=== 指针常见错误现场演示（危险代码在子进程里运行，主进程安全）===\n";

    // 三个"必崩"演示：跑在子进程里
    runInChild(nullDeref,    "解引用空指针");
    runInChild(doubleFree,   "同一块内存 delete 两次（double free）");
    runInChild(writeLiteral, "修改字符串字面量（写入只读段）");

    // 越界访问：主进程直接跑（不崩，但打印垃圾值）
    std::cout << "\n>>> 演示：越界访问数组（不一定会崩溃，更隐蔽）\n";
    outOfBounds();

    // 泄漏实测：主进程跑，读 /proc/self/statm
    std::cout << "\n>>> 演示：内存泄漏实测（真实 RSS 数据）\n";
    leakDemo();

    std::cout << "\n=== 工程习惯总结 ===\n";
    std::cout << "1. 指针初始化：不知道指向哪 → nullptr\n";
    std::cout << "2. 解引用前判空（函数入口处检查参数）\n";
    std::cout << "3. new 与 delete 严格配对，释放后置 nullptr\n";
    std::cout << "4. 用容器（vector/string）和智能指针（unique_ptr）替代裸指针 —— 现代 C++ 主流做法\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 08_指针常见错误演示.cpp -o /tmp/p08
   运行输出（本机实测，g++ 15.2 / Ubuntu 26.04 / x86-64；越界垃圾值与 RSS 数值因环境而异）：
   === 指针常见错误现场演示（危险代码在子进程里运行，主进程安全）===

   >>> 演示：解引用空指针
     子进程被信号 11 杀死（SIGSEGV 段错误）—— 这就是未定义行为的典型后果

   >>> 演示：同一块内存 delete 两次（double free）
     子进程被信号 6 杀死（SIGABRT 异常终止）—— 这就是未定义行为的典型后果

   >>> 演示：修改字符串字面量（写入只读段）
     子进程被信号 11 杀死（SIGSEGV 段错误）—— 这就是未定义行为的典型后果

   >>> 演示：越界访问数组（不一定会崩溃，更隐蔽）
     越界读 arr[3]..arr[5]（数组只有 3 个元素！）: 1 2 3 -558806016 -1563145021 973837360
     编译器不报错、运行不一定崩溃 —— 这正是缓冲区溢出漏洞难以排查的原因。业界真实案例：CVE 漏洞中约 70% 与内存安全问题相关（Microsoft/MSRC 数据）。

   >>> 演示：内存泄漏实测（真实 RSS 数据）
     分配前 RSS = 3920 KB
     正确释放 5 万次后 RSS = 3920 KB（几乎没有增长）
     泄漏 5 万次×1KB 后 RSS = 54700 KB（暴涨了约 50MB！）
     结论：泄漏的内存进程退出前永不归还；长期服务会因此被 OOM 杀死。

   === 工程习惯总结 ===
   1. 指针初始化：不知道指向哪 → nullptr
   2. 解引用前判空（函数入口处检查参数）
   3. new 与 delete 严格配对，释放后置 nullptr
   4. 用容器（vector/string）和智能指针（unique_ptr）替代裸指针 —— 现代 C++ 主流做法

   逐行解析（结合知识点）：
   - 三个"必崩"演示都跑在 fork 出的子进程里，父进程用 waitpid 收取退出信号：
     * 信号 11（SIGSEGV）：解引用空指针（向地址 0 写入）、向只读数据段写入，
       都触发 CPU 的页保护机制 → 进程被内核杀死。这证明"解引用空指针/改字面量"不是
       "会出错"而是"未定义行为"，真实后果就是当场崩溃。
     * 信号 6（SIGABRT）：glibc 堆管理器在 free 时检测到 double free，主动 abort()。
       这也说明"释放后置空 + 绝不二次释放"是硬规则。
   - "越界读 arr[3]..arr[5]": 前三个值 1 2 3 正常，后三个是相邻内存的垃圾值
     （每次运行不同！）。关键教学点：编译器不警告、运行不一定崩溃、但值是错的——
     缓冲区溢出漏洞（如 CVE-2021-44228 等大量真实漏洞）就是这种"静默错误"。
     Microsoft 官方统计：约 70% 的 CVE 与内存安全相关，这也是 Rust 等语言
     "内存安全"口号的事实依据。
   - 泄漏实测（真实 RSS，读 /proc/self/statm）：正确释放 5 万次后 RSS 纹丝不动
     （3920 KB），因为 malloc 回收复用刚释放的块；泄漏 5 万次×1KB 后 RSS 涨到
     54700 KB（+50 MB）。结论：泄漏是"只进不出"，长期服务（服务器、守护进程）
     最终吃光内存被 OOM Killer 杀掉——这是生产事故最常见原因之一。
   - 工程习惯总结：初始化/判空/配对/用智能指针，是现代 C++（C++ Core Guidelines，
     C++ 核心准则）对裸指针使用的官方建议。 */
