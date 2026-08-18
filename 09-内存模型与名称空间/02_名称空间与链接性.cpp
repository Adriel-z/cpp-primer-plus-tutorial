// ============================================================================
// 文件名 : 02_名称空间与链接性.cpp —— 《C++ Primer Plus》第 9 章下半场
// 知识点 : 名称空间（namespace）与链接性（linkage）：extern 跨文件共享、
//          using 声明 vs using 指令、内部/外部链接、ODR 与头文件守卫
// 学习目标 :
//   1. namespace 定义 / 嵌套（含 C++17 简写）/ 别名 / 匿名名称空间
//   2. using 声明（明确引入一个名字）vs using 指令（引入整个名称空间的名字），
//      弄清什么时候会撞车、撞车时编译器的真实报错长什么样
//   3. extern 跨文件共享变量：两个 .cpp 一起编译，验证"同一个对象"
//   4. 内部链接（static / 匿名名称空间）与外部链接的可见性差异
//   5. 头文件守卫：#pragma once 与 #ifndef 两种写法的真实对比
// 编译运行（多文件编译，本章首次出现——两个 .cpp 一起交给 g++）:
//   g++ -std=c++17 -Wall -Wextra -pedantic 02_名称空间与链接性.cpp support_globals.cpp -o /tmp/02_名称空间与链接性.bin
//   /tmp/02_名称空间与链接性.bin
// 依赖关系：
//   02_名称空间与链接性.cpp  ──include──▶ support_shared.h（#pragma once 守卫）
//        │  ──include──▶ support_guard.h（#ifndef 守卫）
//        │  ──extern──▶  support_globals.cpp 里定义的 g_shared_counter / 函数
//   注意：编译命令里必须列出所有 .cpp（编译器把每个 .cpp 编译成 .o 再链接），
//         只写主文件会报 "undefined reference to `g_shared_counter'"。
// ============================================================================

#include <iostream>   // std::cout

// 故意把两个头文件各 include 两次：守卫（#pragma once / #ifndef）会拦下第二次。
// 如果没有守卫，同一个声明展开两遍 → "redefinition of ..." 编译错误（见 README 真实报错）。
#include "support_shared.h"
#include "support_shared.h"
#include "support_guard.h"
#include "support_guard.h"

// ----------------------------------------------------------------------------
// extern 声明：跨文件使用 support_globals.cpp 里定义的名字
// ----------------------------------------------------------------------------
// extern 声明 = 只声明、不定义（没有初始化器/函数体）。告诉编译器：
// "这个名字在别的翻译单元里有定义，链接时帮我找到它。"
// 定义只能有一份（ODR），但 extern 声明想写多少份都行。
extern int g_shared_counter;               // 引用 support_globals.cpp 里的定义（外部链接）
int bump_shared();                         // 函数：声明与定义分离（原型就是声明）
int get_file_local();                      // 读取 support_globals.cpp 的 static 变量
int get_hidden();                          // 读取匿名名称空间变量
int* shared_counter_addr();                // 返回共享变量的地址，用于验证"同一个对象"

// ----------------------------------------------------------------------------
// 名称空间的定义与嵌套
// ----------------------------------------------------------------------------
// 名称空间 = 给一组名字加"姓氏"，解决大型程序/第三方库的命名冲突
// （经典例子：两个库都定义了 String 类，冲突 → 各放各的名称空间）。
namespace outer {                          // 定义名称空间 outer
    int x = 1;                             // 完整名是 outer::x
    namespace inner {                      // 传统嵌套写法：外层套内层
        int x = 2;                         // 完整名 outer::inner::x
    }
}

namespace outer::deeper {                  // C++17 简写：等价于 namespace outer { namespace deeper {
    int x = 3;                             // 完整名 outer::deeper::x
}

namespace alias_ns = outer::inner;         // 名称空间别名：给长名称空间起短名
                                           // （STL 里 std 是唯一标准名称空间；工程上常见
                                           //  namespace mylib = com::example::core;）

// 两个"同名不同家"的变量，用来演示 using 声明与 using 指令的冲突规则
namespace A { int val = 10; }
namespace B { int val = 20; }

// ----------------------------------------------------------------------------
// main
// ----------------------------------------------------------------------------
int main() {
    // ---- 1) using 声明：把 A::val 明确引入当前作用域 ----
    // using 声明 = 指名道姓地引入"一个"名字，此后裸写 val 就是 A::val。
    using A::val;
    std::cout << "[1] using 声明后，裸写 val = " << val
              << "（即 A::val），B::val = " << B::val << '\n';

    // 注意：即使再加 using namespace B;（using 指令），裸写 val 仍然解析到 A::val
    // —— 标准规定 using 声明优先于 using 指令。
    // 真正的歧义发生在【两条 using 指令】同时引入同名：
    //   using namespace A; using namespace B; 然后裸写 val → 编译错误
    //   "error: reference to 'val' is ambiguous"（README 里有真实报错全文）。
    // 所以工程规范：.cpp 里尽量用 using 声明，少用 using namespace（尤其别在头文件里写）。

    // ---- 2) extern 跨文件共享变量：验证"真的是同一个对象" ----
    std::cout << "[2] 主文件读到 g_shared_counter = " << g_shared_counter << '\n';
    std::cout << "    主文件视角地址 = " << &g_shared_counter
              << "，support_globals.cpp 视角地址 = " << shared_counter_addr() << '\n';
    std::cout << "    两个地址相同？"
              << (&g_shared_counter == shared_counter_addr() ? "是 —— 同一个对象" : "否") << '\n';
    int r = bump_shared();                 // 函数定义在另一个 .cpp，这里只有声明
    std::cout << "    bump_shared() 返回 " << r
              << "，主文件再读 g_shared_counter = " << g_shared_counter << '\n';

    // ---- 3) 内部链接：static 与匿名名称空间都"只在本文件可见" ----
    // 主文件不能直接写 s_file_local / hidden_value（编译错误，见 README），
    // 只能通过 support_globals.cpp 提供的访问函数拿到值。
    std::cout << "[3] 通过访问函数读到 static 变量 = " << get_file_local()
              << "，匿名名称空间变量 = " << get_hidden() << '\n';
    std::cout << "    它们都是内部链接：别的 .cpp 直接访问会编译失败\n";

    // ---- 4) 名称空间嵌套与别名 ----
    std::cout << "[4] outer::x = " << outer::x
              << "，outer::inner::x = " << outer::inner::x
              << "，outer::deeper::x = " << outer::deeper::x << '\n';
    std::cout << "    别名 alias_ns::x = " << alias_ns::x
              << "（就是 outer::inner::x）\n";

    // ---- 5) 头文件里的定义被多个 TU 共享：C++17 内联变量 / 内联函数 ----
    // shared::version 是 inline 变量：support_globals.cpp 也包含这个头文件，
    // 两个 TU 各编译出一份"候选定义"，链接器合并成同一个对象，不违反 ODR。
    std::cout << "[5] shared::version = " << shared::version
              << "，guarded::magic = " << guarded::magic << '\n';
    std::cout << "    shared::add(2,3) = " << shared::add(2, 3)
              << "，guarded::triple(4) = " << guarded::triple(4) << '\n';
    std::cout << "    shared::PI = " << shared::PI << "（constexpr，每 TU 一份拷贝）\n";

    return 0;
}

// ============================================================================
// 运行结果与解析（真实编译运行输出，2026-08 于 Ubuntu 26.04 / g++ 15.2 / x86-64）
// 编译：g++ -std=c++17 -Wall -Wextra -pedantic 02_名称空间与链接性.cpp support_globals.cpp -o /tmp/02_名称空间与链接性.bin
//   （零警告）
// 运行输出：
// ----------------------------------------------------------------------------
// [1] using 声明后，裸写 val = 10（即 A::val），B::val = 20
// [2] 主文件读到 g_shared_counter = 100
//     主文件视角地址 = 0x5bf59354d02c，support_globals.cpp 视角地址 = 0x5bf59354d02c
//     两个地址相同？是 —— 同一个对象
//     bump_shared() 返回 101，主文件再读 g_shared_counter = 101
// [3] 通过访问函数读到 static 变量 = 200，匿名名称空间变量 = 300
//     它们都是内部链接：别的 .cpp 直接访问会编译失败
// [4] outer::x = 1，outer::inner::x = 2，outer::deeper::x = 3
//     别名 alias_ns::x = 2（就是 outer::inner::x）
// [5] shared::version = 9，guarded::magic = 42
//     shared::add(2,3) = 5，guarded::triple(4) = 12
//     shared::PI = 3.14159（constexpr，每 TU 一份拷贝）
// ----------------------------------------------------------------------------
// 逐行解析：
//   1. using 声明让裸 val 稳定等于 A::val(10)，B::val 必须带前缀访问 ——
//      using 声明是"精确引入"，不会带来歧义。
//   2. 主文件与 support_globals.cpp 打印的地址完全相同 → extern 声明访问的
//      确实是"同一个对象"；bump_shared() 改完，主文件立刻看到新值，
//      证明跨翻译单元共享的是同一份存储（不是拷贝）。
//   3. static / 匿名名称空间变量只能经访问函数读取 —— 内部链接名字
//      不出现在其他 TU 的符号表里。
//   4. 嵌套名称空间的完整名 outer::inner::x / outer::deeper::x 都能解析；
//      别名 alias_ns::x 与 outer::inner::x 是同一个东西。
//   5. inline 变量 / inline 函数在头文件中定义、多 TU 共享，链接零错误 ——
//      C++17 内联变量的意义（C++17 之前头文件定义变量会报 multiple definition）。
// 错误演示（编译期/链接期真实报错，见 README 完整上下文）：
//   * 两个 .cpp 各定义一次 int counter → ld: multiple definition of `counter'
//     （MSVC 报 error LNK2005：counter 已在 *.obj 中定义）
//   * using namespace A; using namespace B; 后裸写 val
//     → error: reference to 'val' is ambiguous（候选 A::val 与 B::val）
//   * 头文件无守卫被 include 两次 → error: redefinition of 'struct Point'
//   * 主文件直接访问别的 TU 的 static 变量 → error: 's_file_local' was not
//     declared in this scope
// ============================================================================
