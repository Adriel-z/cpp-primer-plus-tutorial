/*
 * ============================================================
 * 04_new与delete动态内存.cpp —— 堆内存的分配与释放
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 4 章 复合类型 —— new/delete
 * 学习目标：
 *   1. 理解栈内存与堆内存的本质区别（谁分配、谁管理、生命周期）
 *   2. 掌握 new / delete、new[] / delete[] 的正确配对
 *   3. 认识内存泄漏与悬垂指针这两大杀手
 *   4. 观察堆地址向上增长、栈地址向下增长的真实规律
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 04_new与delete动态内存.cpp -o /tmp/p04
 *   /tmp/p04
 * ============================================================
 */
#include <iostream>

int main() {
    // ---------- 1. 栈上的变量：由编译器自动分配与回收 ----------
    // 局部变量在函数入口分配，在函数退出时自动销毁 —— 无需（也不能）手动释放
    int stackVar = 100;
    std::cout << "栈变量 stackVar 地址 = " << &stackVar << '\n';

    // ---------- 2. 堆上的变量：用 new 手动分配，用 delete 手动释放 ----------
    // new 返回的是"指针"：堆内存没有名字，只能通过指针访问
    int* heapInt = new int(42);          // 在堆上分配一个 int，初始值 42
    std::cout << "堆变量 heapInt 地址 = " << heapInt << '\n';
    std::cout << "堆上存放的值      = " << *heapInt << '\n';

    // 观察：栈地址与堆地址的大小关系 —— 在 x86-64 Linux 上，
    // 栈地址通常在 0x7ffc...（高位），堆地址通常在 0x55.../0x5...（低位）
    // 说明栈向下增长（高地址往低地址长），堆向上增长（低地址往高地址长）
    int anotherStack = 200;
    std::cout << "另一个栈变量地址 = " << &anotherStack << '\n';

    // ---------- 3. new[] 与 delete[]：分配数组 ----------
    // 动态数组的大小可以是运行时才决定的变量（栈上数组则必须是编译期常量）
    size_t n = 5;
    int* heapArr = new int[n];           // 在堆上分配 n 个 int
    for (size_t i = 0; i < n; ++i) {
        heapArr[i] = static_cast<int>(i * 10);   // 填入 0, 10, 20, 30, 40
    }
    std::cout << "动态数组内容: ";
    for (size_t i = 0; i < n; ++i) {
        std::cout << heapArr[i] << ' ';
    }
    std::cout << '\n';

    // ---------- 4. 释放：与分配严格配对 ----------
    // new  → delete      new[] → delete[]
    // 配对错误是未定义行为（new[] 却用 delete 释放，可能崩溃或泄漏）：
    delete heapInt;                      // 释放单个对象
    heapInt = nullptr;                   // 释放后置空，防止悬垂（见下）

    delete[] heapArr;                    // 释放数组
    heapArr = nullptr;

    // ---------- 5. 内存泄漏：分配了却不释放 ----------
    // 泄漏的堆内存直到进程退出才被操作系统回收。
    // 长期运行的服务（服务器、游戏）泄漏最终会吃光内存，被 OOM Killer 杀掉。
    // 演示（有意的泄漏，只泄漏 3 个以免污染本机）：
    for (int i = 0; i < 3; ++i) {
        int* leaked = new int(i);        // 故意不 delete —— 内存泄漏
        (void)leaked;                    // 避免"未使用变量"警告
    }
    std::cout << "上面泄漏了 3 个 int（24 字节）。真实项目里用 RAII 杜绝泄漏，"
                 "详见 12-类和动态内存分配 与 18-C++新标准 的智能指针。\n";

    // ---------- 6. 悬垂指针：释放后仍然持有旧地址 ----------
    int* dangle = new int(7);
    delete dangle;                       // 内存已归还，但 dangle 仍记录着旧地址
    std::cout << "delete 后 dangle 的值（地址） = " << dangle << '\n';
    // *dangle 现在是未定义行为：那块内存可能被重新分配、内容任意。
    // 正确做法：delete 后立刻 dangle = nullptr;（置空后解引用会崩溃，但至少"可发现"）
    dangle = nullptr;

    std::cout << "new/delete 配对铁律：new↔delete，new[]↔delete[]，释放后置空。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 04_new与delete动态内存.cpp -o /tmp/p04
   运行输出（本机实测；地址每次运行略有不同）：
   栈变量 stackVar 地址 = 0x7fffa16a8324
   堆变量 heapInt 地址 = 0x562b6565e030
   堆上存放的值      = 42
   另一个栈变量地址 = 0x7fffa16a8328
   动态数组内容: 0 10 20 30 40
   上面泄漏了 3 个 int（24 字节）。真实项目里用 RAII 杜绝泄漏，详见 12-类和动态内存分配 与 18-C++新标准 的智能指针。
   delete 后 dangle 的值（地址） = 0x562b6565e390
   new/delete 配对铁律：new↔delete，new[]↔delete[]，释放后置空。

   逐行解析（结合知识点）：
   - 栈地址 0x7fff...（高位段）vs 堆地址 0x562b...（低位段）：两类内存位于完全不同的
     虚拟地址区域。栈向下增长（后声明的 anotherStack = 0x...8328 比 stackVar = 0x...8324 大，
     即地址反向），堆向上增长——这是 x86-64 Linux 的标准内存布局（详见 09 文件夹的实测图）。
   - "堆上存放的值 = 42"：new int(42) 在堆上分配并初始化；堆内存没有名字，
     只能通过指针 heapInt 访问——这就是"指针是访问动态内存的唯一入口"。
   - "动态数组内容: 0 10 20 30 40"：new[] 支持运行时大小（n 是变量），
     栈上数组则要求编译期常量大小——动态内存解决"数据量运行时才知道"的问题。
   - "上面泄漏了 3 个 int（24 字节）"：故意泄漏演示；长期服务累积泄漏会被 OOM 杀掉。
     08 例程里用 /proc/self/statm 实测了泄漏 vs 正确释放的 RSS 差异（50MB 量级）。
   - "delete 后 dangle 的值 = 0x562b6565e390"：delete 只是把内存还给堆管理器，
     dangle 里还残留旧地址（悬垂指针）。此时 *dangle 是未定义行为——
     立即 dangle = nullptr 是标准做法（置空后解引用至少会崩溃而不是静默出错）。 */
