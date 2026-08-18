// ============================================================================
// 03_数组与函数.cpp —— 数组传参退化、显式传长度、std::size、std::array
// ============================================================================
// 对应知识点：C++ Primer Plus 第 4 章《复合类型》之数组部分（与函数结合），
//             并为第 16 章《string 类与标准模板库》做衔接
// 学习目标：
//   1. 数组传参时退化为指针：函数内 sizeof 失效（8 字节指针），长度必须显式传
//   2. 用模板引用形参 const int (&a)[N] 保留数组的类型与长度（C++ 惯用法）
//   3. std::size 与范围 for 的适用边界：只认"真数组/容器"，不认裸指针
//   4. C++17 的 std::array：零开销、长度焊死在类型里、可整体拷贝、.at() 抛异常
// 编译运行（要求零警告通过）：
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_数组与函数.cpp -o /tmp/03_数组与函数.bin
//   /tmp/03_数组与函数.bin
// ============================================================================

#include <iostream>   // std::cout：标准输出流
#include <iterator>   // std::size（C++17）：对"真数组/容器"返回元素个数
#include <array>      // std::array（C++11 引入，C++17 下成熟使用）
#include <stdexcept>  // std::out_of_range：std::array::at 越界时抛出的异常类型

// ---------- 错误示范：形参写成数组样子，误以为能拿到"整个数组" ----------
// 形参 int a[] 与 int* a 完全等价——"数组形参"只是语法糖，编译器把它当指针。
// 本文件用 int* 形式书写以保持零警告；若写成 int a[] 再对 a 取 sizeof，
// g++ 会额外警告 -Wsizeof-array-argument（其实是在帮你识别这个陷阱）。
void print_bad(const int* a) {            // 等价于 const int a[]
    // 致命误区 1：sizeof(a) 是指针大小（x86-64 上 8 字节），不是数组大小！
    std::cout << "[错误示范] 函数内 sizeof(a) = " << sizeof(a) << " 字节\n";
    // 致命误区 2：若照搬"sizeof/sizeof[0] 求长度"惯用法，得到 8/4 = 2，
    // 而真实数组有 5 个元素——这个"2"是错的，用它做循环边界必出 bug。
    // 说明：写成一行 sizeof(a)/sizeof(a[0]) 时，g++ 的 -Wsizeof-pointer-div
    // 警告会当场指出"这是指针除法，算不出元素个数"（编译器帮你抓坑）；
    // 这里拆成两个中间变量仅为演示输出，实际工程中应直接听从该警告。
    std::size_t sz_ptr = sizeof(a);       // 指针大小：8 字节（x86-64）
    std::size_t sz_elem = sizeof(a[0]);   // 元素大小：4 字节（int）
    std::cout << "[错误示范] sizeof(a)/sizeof(a[0]) = " << sz_ptr / sz_elem
              << "（错误答案！真实长度是 5）\n";
    // 结论：函数只收到一个"不知道有多长"的指针，这就是无数越界 bug 的根源。
}

// ---------- 正确做法 1：把长度作为参数显式传进来 ----------
// 调用者负责保证"指针 + 长度"的配对正确；函数内用 n 做边界，不越界。
void print_ok(const int* a, std::size_t n) {   // const：函数只读不写，更安全
    std::cout << "显式传长度遍历 " << n << " 个元素: ";
    for (std::size_t i = 0; i < n; ++i) {      // 用 size_t 与下标比较（无符号对无符号）
        std::cout << a[i] << " ";
    }
    std::cout << "\n";
}

// ---------- 正确做法 2（C++ 惯用法）：模板引用形参保留数组类型与长度 ----------
// 形参 const int (&a)[N] 是"对长度为 N 的 int 数组的引用"。
// 实参传真数组时，编译器自动推导出 N（这里是 5）——数组没有退化！
// 因此 sizeof(a) 是完整数组大小，范围 for 可用，且零运行时开销（N 是编译期常量）。
template <std::size_t N>                    // N 是模板参数：编译期常量
void print_template(const int (&a)[N]) {    // 数组引用：&a 必须加括号（引用数组）
    std::cout << "[模板] 推导出 N = " << N << "，sizeof(a) = " << sizeof(a)
              << " 字节（数组未退化，等于真数组大小）\n";
    // 数组类型被保留，范围 for 安全可用（边界由编译期常量 N 决定）：
    std::cout << "[模板] 范围 for 遍历: ";
    for (int v : a) {                       // 对"真数组引用"范围 for 永远合法
        std::cout << v << " ";
    }
    std::cout << "\n";
}

// ---------- std::array 按值传参：长度是类型的一部分，不会丢 ----------
// std::array<int,5> 的"5"写在类型里，所以按值传参、返回都行，永不退化。
void print_array_by_value(std::array<int, 5> a) {   // 按值传参：复制 20 字节
    std::cout << "按值传入 std::array，a.size() = " << a.size()
              << "（长度焊死在类型里，没丢！）\n";
    // 注意：这里形参类型是 std::array<int,5>，与 int[5] 完全不同——
    // 它是一个"内含 int[5] 的结构体"，传参时整体复制，不涉及指针退化。
}

// ---------- 真实场景：求最高分（显式传长度，工程中的典型写法） ----------
// 传入"指针 + 长度"，函数内用长度做边界——这是 C 风格 API 的标准约定
//（C 标准库的 qsort、memcpy 等都是"指针 + 长度"模式）。
int max_score(const int* scores, std::size_t n) {
    int best = scores[0];                   // 先假定第一个是最高分
    for (std::size_t i = 1; i < n; ++i) {   // 从第二个开始比较
        if (scores[i] > best) {             // 发现更高的就更新
            best = scores[i];
        }
    }
    return best;                            // 返回最高分
}

int main() {
    // ---------- 1. 数组传参 = 退化为指针，sizeof 在函数内失效 ----------
    int scores[5] = {95, 87, 76, 91, 84};   // 5 个成绩
    std::cout << "main 里 sizeof(scores) = " << sizeof(scores)
              << " 字节（真数组，5 个 int）\n";
    print_bad(scores);                      // 实参是数组名 → 自动退化为 int* 指针
    // 上面两行输出对比：main 里 sizeof 是 20，函数里 sizeof 是 8——
    // 数组"不带走"自己的长度，这是 C 风格数组与生俱来的缺陷。

    // ---------- 2. 显式传长度 ----------
    // std::size(scores) 在"数组还是真数组"时可用，返回编译期常量 5：
    print_ok(scores, std::size(scores));    // 指针 + 长度，标准 C 风格接口
    std::cout << "最高分 = " << max_score(scores, std::size(scores)) << "\n";

    // ---------- 3. std::size 与范围 for 的适用边界 ----------
    // std::size 只接受"真数组或容器"，不接受裸指针——这是设计好的防护。
    // 下面的代码如果取消注释会编译失败（错误信息见文件末尾注释块）：
    //   int* p = scores;
    //   std::cout << std::size(p);          // 错误：size 不接受 int*
    // 同理，范围 for 也不接受裸指针：
    //   for (int v : p) { }                 // 错误：begin/end 对裸指针无定义
    // 换句话说：一旦数组退化成指针，编译器就会在"编译期"拦住你——
    // 这比 C 语言（静默接受、运行时爆炸）安全得多。

    // ---------- 4. C++17 的 std::array：把"长度"焊死在类型里 ----------
    // 背景：C 风格数组的痛点（传参退化、不能整体赋值/返回、没有 .size()）
    // 催生了 std::array——STL 对"定长数组"的封装，C++11 引入，C++17 已成熟。
    // 关键性质：内存布局与 C 数组完全一致，零额外开销。
    std::array<int, 5> arr = {95, 87, 76, 91, 84};   // 模板参数：<元素类型, 长度>

    // 零开销验证（编译期断言）：std::array<int,5> 就是"包着 int[5] 的结构体"，
    // 大小与 int[5] 完全相同（都是 20 字节），没有 vtable、没有管理字段。
    static_assert(sizeof(std::array<int, 5>) == sizeof(int[5]),
                  "std::array 与 C 数组大小完全一致（零开销）");
    std::cout << "sizeof(std::array<int,5>) = " << sizeof(arr)
              << " 字节（与 int[5] 相同，零开销）\n";

    // .size() 永远可用（编译期常量），不依赖"数组是否退化"：
    std::cout << "arr.size() = " << arr.size() << "\n";

    // 可以整体拷贝/赋值——C 数组做不到（int b[5] = a; 是编译错误，见文末注释）：
    std::array<int, 5> copy = arr;          // 逐元素复制整个数组（值语义）
    copy[0] = 0;                            // 改 copy 不影响 arr（深拷贝）
    std::cout << "copy[0] = " << copy[0] << "，arr[0] = " << arr[0]
              << "（整体拷贝，互不影响）\n";

    // 越界策略对比：
    //   operator[]：与 C 数组一样不检查边界（性能优先，沿用 C 语义）；
    //   .at()：运行时检查边界，越界抛出 std::out_of_range 异常。
    // 工程建议：性能热点用 operator[]，调试/教学/输入不可信场景用 .at()。
    try {
        std::cout << arr.at(100) << "\n";   // 越界！.at 直接抛异常，这行打印不会执行
    } catch (const std::out_of_range& e) {  // 捕获 std::array 抛出的越界异常
        std::cout << "arr.at(100) 抛出异常: " << e.what() << "\n";
    }

    // std::array 传参按值/按引用都行，长度永远不丢：
    print_array_by_value(arr);              // 按值传参

    // 范围 for 对 std::array 同样安全：
    std::cout << "范围 for 遍历 std::array: ";
    for (int v : arr) {                     // std::array 有 begin/end，可被范围 for 使用
        std::cout << v << " ";
    }
    std::cout << "\n";

    // ---------- 5. 与后续 STL 章节的衔接 ----------
    // std::array 属于 STL 容器家族（<array> 头文件）：支持迭代器、std::sort、
    // std::accumulate 等标准算法（第 16 章《string 类与标准模板库》系统学习）。
    // 经验法则：定长数组用 std::array，变长数组用 std::vector——
    // 都不再需要手动处理"退化 + 显式传长度"这对老坑。
    // C 风格裸数组仍然存在的理由：与 C 库/系统调用接口对接（如 POSIX read 的
    // 缓冲区）、极少数极致性能场景——但"裸数组 + 手动长度"的组合应视为危险品。

    return 0;                               // main 返回 0 表示正常结束
}

// ============================================================================
// 编译错误示范（教学参考：这些代码如果取消注释会编译失败，故只放在注释里）：
//   1) std::size 不接受裸指针：
//        int* p = scores;
//        std::cout << std::size(p);
//      → error: no matching function for call to 'size(int*&)'
//        note: candidate: 'template<class _Tp, unsigned long _Nm>
//              constexpr std::size_t size(const _Tp (&)[_Nm])'
//      含义：std::size 只接受"真数组引用/容器"，指针不匹配——
//      编译器在编译期就拦住了退化陷阱，不会等到运行时越界。
//   2) 范围 for 不接受裸指针：
//        int* p = scores;
//        for (int v : p) { }
//      → error: 'begin' was not declared for this scope（p 没有 begin/end）
//   3) C 数组不能整体赋值/拷贝：
//        int b[5] = scores;
//      → error: invalid initializer（数组不能用另一个数组初始化）
//      这正是 std::array 存在的理由之一。
// ----------------------------------------------------------------------------
// 【运行结果与解析】（真实编译运行输出，g++ 15.2 / Ubuntu 26.04 / x86-64）
// ----------------------------------------------------------------------------
// 编译：
//   $ g++ -std=c++17 -Wall -Wextra -pedantic 03_数组与函数.cpp -o /tmp/03_数组与函数.bin
//   （零警告通过）
// 运行：
//   $ /tmp/03_数组与函数.bin
//
// main 里 sizeof(scores) = 20 字节（真数组，5 个 int）
// [错误示范] 函数内 sizeof(a) = 8 字节
// [错误示范] sizeof(a)/sizeof(a[0]) = 2（错误答案！真实长度是 5）
// 显式传长度遍历 5 个元素: 95 87 76 91 84 
// 最高分 = 95
// sizeof(std::array<int,5>) = 20 字节（与 int[5] 相同，零开销）
// arr.size() = 5
// copy[0] = 0，arr[0] = 95（整体拷贝，互不影响）
// arr.at(100) 抛出异常: array::at: __n (which is 100) >= _Nm (which is 5)
// 按值传入 std::array，a.size() = 5（长度焊死在类型里，没丢！）
// 范围 for 遍历 std::array: 95 87 76 91 84 
//
// 【逐行解析】
// 1. "main 里 sizeof(scores) = 20 / 函数内 sizeof(a) = 8"：
//    同一个数组，在定义处 sizeof 是 20（5 个 int），传进函数后变成 8——
//    因为数组名作为实参自动退化为指针（int*），sizeof 对指针永远返回指针大小
//    （x86-64 为 8）。这是数组与函数交互的第一条铁律：数组不带走长度。
// 2. "[错误示范] sizeof(a)/sizeof(a[0]) = 2"：
//    把一维数组的"求长度惯用法"照搬进函数，得到 8/4=2 的错误结果——
//    用它做循环边界，最多只遍历前 2 个元素（漏数据）或越界（崩程序）。
//    这是初学者最常见的数组 bug 之一，也是面试必问题。
// 3. "显式传长度遍历 5 个元素: 95 87 76 91 84 / 最高分 = 95"：
//    "指针 + 长度"是 C/C++ 工程的标准约定（C 标准库 qsort/memcpy 均如此）。
//    std::size(scores) 在 main 里返回编译期常量 5；max_score 内用 n 做边界，
//    遍历正确且不越界——正确做法的样板。
// 4. "sizeof(std::array<int,5>) = 20 / arr.size() = 5"：
//    static_assert 在编译期验证 std::array 与 int[5] 大小一致（零开销），
//    .size() 返回 5——长度是类型的一部分（模板参数），永远不会因传参丢失。
// 5. "copy[0] = 0，arr[0] = 95"：
//    std::array 支持整体赋值（值语义深拷贝），改 copy 不影响 arr；
//    C 数组做不到这点（int b[5] = a; 是编译错误）。
// 6. "arr.at(100) 抛出异常: array::at: __n (which is 100) >= _Nm (which is 5)"：
//    .at() 做了运行时边界检查：100 >= 5，抛出 std::out_of_range，程序被
//    try/catch 接住。对比 01 例程里裸数组的越界（静默破坏相邻数据），
//    std::array 提供了"可选的"安全出口——需要性能时用 operator[]，需要
//    安全时用 .at()。这是 C++ 相对 C 在数组安全上提供的工程化改进。
// 7. "按值传入 std::array，a.size() = 5"：
//    按值传参复制了整个数组，但"5"写在类型里，size() 照常返回 5——
//    对比第 1 点裸数组传参后 sizeof 变 8，std::array 彻底解决了退化问题。
// 8. "范围 for 遍历 std::array: 95 87 76 91 84"：
//    std::array 提供 begin/end（容器协议），范围 for 直接可用且不越界；
//    裸数组只在"仍是真数组"时能用范围 for（见 01 例程），退化为指针后
//    编译期就会报错（见本文件注释里的错误示范 2）。
// ============================================================================
