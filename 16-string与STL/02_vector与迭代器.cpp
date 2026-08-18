// ============================================================================
// 文件：02_vector与迭代器.cpp
// 知识点：《C++ Primer Plus》第 16 章 —— vector 与迭代器
//         基本用法 / 扩容机制实测 / reserve 预分配性能收益 /
//         迭代器基础 / 迭代器失效（UB 危险 + erase 正确用法）/ 与 C 数组互操作
// 学习目标：
//   1. 掌握 vector 基本操作：push_back / size / capacity / at / front / back
//   2. 实测扩容规律：GCC libstdc++ 容量按 2 倍翻倍（1→2→4→8→16→32…）
//   3. 实测 reserve 的收益：push_back 1000 万次的耗时对比
//   4. 掌握迭代器五类操作：begin/end、解引用 *、自增 ++、随机访问 +n
//   5. 理解迭代器失效：扩容后旧迭代器指向已释放内存（UB），erase 返回下一个
//      迭代器是标准用法
//   6. data() 与 C 数组互操作：vector 与 C 库函数无缝衔接
// 编译运行：
//   g++ -std=c++17 -Wall -Wextra -pedantic 02_vector与迭代器.cpp -o /tmp/02_vector与迭代器.bin
//   /tmp/02_vector与迭代器.bin
// ============================================================================

#include <chrono>    // steady_clock：扩容性能实测计时
#include <cstdio>    // printf：%zu 打印 size_t
#include <cstring>   // memcpy：C 风格内存拷贝（演示 data() 互操作）
#include <iostream>  // std::cout / std::endl
#include <iterator>  // std::distance：求两个迭代器之间的距离
#include <stdexcept> // std::out_of_range：at() 越界时抛出的异常类型
#include <vector>    // std::vector 动态数组

int main() {
    // -------------------------------------------------------------------
    // 一、基本用法
    // -------------------------------------------------------------------
    std::vector<int> v;             // 默认构造：空 vector，size=0，capacity=0
    v.push_back(10);                // 尾部追加：动态数组的招牌操作，摊销 O(1)
    v.push_back(20);
    v.push_back(30);
    std::cout << "size=" << v.size() << " capacity=" << v.capacity()
              << " front=" << v.front() << " back=" << v.back() << "\n";
    // at() 与 operator[] 的区别：at() 越界抛异常，[] 越界是 UB（不检查）
    try {
        (void)v.at(5);              // 越界访问：at() 会抛 std::out_of_range
                                    // （(void) 丢弃返回值，避免 nodiscard 警告）
    } catch (const std::out_of_range& e) {
        std::cout << "v.at(5) 抛出: " << e.what() << "\n";
    }
    v.pop_back();                   // 删除尾部元素（不释放容量）
    std::cout << "pop_back 后 size=" << v.size() << "\n";

    // -------------------------------------------------------------------
    // 二、扩容机制实测：容量按 2 倍翻倍（GCC libstdc++ 实现）
    // -------------------------------------------------------------------
    std::vector<int> g;
    std::printf("--- 连续 push_back 17 次，观察 size/capacity ---\n");
    for (int i = 0; i < 17; ++i) {
        g.push_back(i);
        // 每当 capacity 变化，说明发生了"扩容"：申请新内存 + 搬移全部旧元素
        std::printf("push 第 %2d 个: size=%2zu capacity=%2zu%s\n",
                    i + 1, g.size(), g.capacity(),
                    g.capacity() == g.size() ? "  ← 满载" : "");
    }
    // 规律：capacity 序列为 1,2,4,8,16,32（每次翻倍）。
    // 为什么翻倍而不是 +1？因为这样总共只扩容 O(log n) 次，
    // 搬移总量 ≈ 2 倍最终容量，均摊到每个 push_back 上就是 O(1)。

    // -------------------------------------------------------------------
    // 三、reserve 预分配的性能收益实测（push_back 1000 万次）
    // -------------------------------------------------------------------
    const int M = 10000000;         // 1000 万次 push_back
    auto t0 = std::chrono::steady_clock::now();
    std::vector<int> x;             // 不 reserve：靠自动扩容
    for (int i = 0; i < M; ++i) x.push_back(i);
    auto t1 = std::chrono::steady_clock::now();
    std::vector<int> y;
    y.reserve(static_cast<size_t>(M));  // 预分配 1000 万容量，一次到位
    for (int i = 0; i < M; ++i) y.push_back(i);
    auto t2 = std::chrono::steady_clock::now();
    auto ms = [](auto a, auto b) {   // 计时辅助 lambda
        return std::chrono::duration<double, std::milli>(b - a).count();
    };
    std::printf("无 reserve: %8.3f ms，最终 capacity = %zu\n", ms(t0, t1), x.capacity());
    std::printf("有 reserve: %8.3f ms，最终 capacity = %zu\n", ms(t1, t2), y.capacity());
    // 无 reserve 的最终容量 16777216 = 2^24：10M 被"向上取整"到下一个 2 的幂
    // 有 reserve 的最终容量正好 10000000：内存不多不少

    // -------------------------------------------------------------------
    // 四、迭代器基础：begin/end、*、++、随机访问 +n
    // -------------------------------------------------------------------
    std::vector<int> w = {10, 20, 30, 40, 50};  // 列表初始化（initializer_list）
    std::cout << "正向遍历（通过迭代器改值）: ";
    for (auto it = w.begin(); it != w.end(); ++it) {
        *it += 1;                   // 解引用 *it 拿到元素引用，可读写
        std::cout << *it << " ";
    }
    std::cout << "\n反向遍历（rbegin/rend）    : ";
    for (auto it = w.rbegin(); it != w.rend(); ++it)  // 反向迭代器
        std::cout << *it << " ";
    std::cout << "\n";
    auto mid = w.begin() + 2;       // 随机访问迭代器支持 +n，O(1) 跳转
    std::cout << "w.begin()+2 指向 = " << *mid << "\n";
    std::cout << "distance(begin,end) = "
              << std::distance(w.begin(), w.end()) << "（元素个数）\n";

    // -------------------------------------------------------------------
    // 五、迭代器失效：扩容后旧迭代器变成"野指针"
    // -------------------------------------------------------------------
    std::vector<int> iv = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    auto it = iv.begin();           // 记录扩容前的迭代器（指向旧缓冲首元素）
    std::printf("扩容前: data()=%p, *it=%d\n", (void*)iv.data(), *it);
    for (int i = 0; i < 100; ++i) iv.push_back(i);  // 追加 100 个：必然多次扩容
    // 扩容时 vector 申请更大的新内存并把元素搬过去，旧内存被 free。
    // 迭代器 it 仍保存着旧地址 → 变成"悬垂指针"，读取 *it 是未定义行为(UB)！
    std::printf("扩容后: data()=%p（已搬家）\n", (void*)iv.data());
    std::printf("旧迭代器 &*it=%p（还指旧地址）→ 与 data() 不同，已失效\n",
                (void*)&*it);
    // 注意：这里只打印指针地址（&*it 不读取内存，本身合法），
    // 若真的写 *it 或 *it = 0，就是在读写已 free 的内存——轻则脏数据、
    // 重则段错误或被堆管理器复用造成内存破坏。工程铁律：
    // 对 vector 做任何可能扩容/删除的操作后，旧迭代器一律作废，必须重新获取。

    // erase 的正确用法：erase 返回"被删元素的下一个迭代器"
    std::vector<int> ev = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    for (auto p = ev.begin(); p != ev.end(); ) {   // 注意：++ 不在 for 头里
        if (*p % 2 == 0) p = ev.erase(p);  // 删偶数，erase 返回下一个元素的位置
        else             ++p;             // 不删，才手动前进
    }
    std::cout << "erase 删掉所有偶数后: ";
    for (int n : ev) std::cout << n << " ";   // range-based for（用 begin/end）
    std::cout << "\n";
    // 反例（注释掉，勿运行）：p = ev.erase(p); ++p; —— erase 后 p 已失效，
    // 再 ++p 是 UB，且会"跳过一个元素"，这是最常见的迭代器 bug。

    // -------------------------------------------------------------------
    // 六、vector 与 C 数组互操作：data() 就是裸指针
    // -------------------------------------------------------------------
    int arr[] = {100, 200, 300, 400, 500};       // C 数组
    std::vector<int> cv;
    cv.insert(cv.begin(), arr, arr + 5);         // C 数组 → vector（指针即迭代器）
    std::cout << "从 C 数组拷入: ";
    for (int n : cv) std::cout << n << " ";
    std::cout << "\n";
    std::printf("v.data() == &v[0] : %d（data() 就是首元素地址）\n",
                cv.data() == &cv[0]);
    int buf[5];                                  // C 数组作为"接收方"
    std::memcpy(buf, cv.data(), 5 * sizeof(int)); // vector → C 数组
    std::printf("memcpy 回 C 数组后 buf[2] = %d\n", buf[2]);
    // 行业意义：任何接收 int* 的 C 接口（qsort、OpenGL glBufferData、
    // 网络 send 等）都可以直接传 v.data() + v.size()，无需转换。

    return 0;
}

// ============================================================================
// 运行结果与解析（本机 g++ 15.2 / Ubuntu 26.04 / x86-64 实测输出）
// ============================================================================
// size=3 capacity=4 front=10 back=30
// v.at(5) 抛出: vector::_M_range_check: __n (which is 5) >= this->size() (which is 3)
// pop_back 后 size=2
// --- 连续 push_back 17 次，观察 size/capacity ---
// push 第  1 个: size= 1 capacity= 1  ← 满载
// push 第  2 个: size= 2 capacity= 2  ← 满载
// push 第  3 个: size= 3 capacity= 4
// push 第  4 个: size= 4 capacity= 4  ← 满载
// push 第  5 个: size= 5 capacity= 8
// push 第  6 个: size= 6 capacity= 8
// push 第  7 个: size= 7 capacity= 8
// push 第  8 个: size= 8 capacity= 8  ← 满载
// push 第  9 个: size= 9 capacity=16
// push 第 10 个: size=10 capacity=16
// push 第 11 个: size=11 capacity=16
// push 第 12 个: size=12 capacity=16
// push 第 13 个: size=13 capacity=16
// push 第 14 个: size=14 capacity=16
// push 第 15 个: size=15 capacity=16
// push 第 16 个: size=16 capacity=16  ← 满载
// push 第 17 个: size=17 capacity=32
// 无 reserve:  170.656 ms，最终 capacity = 16777216
// 有 reserve:  120.393 ms，最终 capacity = 10000000
// 正向遍历（通过迭代器改值）: 11 21 31 41 51
// 反向遍历（rbegin/rend）    : 51 41 31 21 11
// w.begin()+2 指向 = 31
// distance(begin,end) = 5（元素个数）
// 扩容前: data()=0x5f0e335d94a0, *it=1
// 扩容后: data()=0x5f0e335d9fd0（已搬家）
// 旧迭代器 &*it=0x5f0e335d94a0（还指旧地址）→ 与 data() 不同，已失效
// erase 删掉所有偶数后: 1 3 5 7 9
// 从 C 数组拷入: 100 200 300 400 500
// v.data() == &v[0] : 1（data() 就是首元素地址）
// memcpy 回 C 数组后 buf[2] = 300
// ============================================================================
// 逐行解析：
// 1. 基本用法：push_back 3 次后 size=3 但 capacity=4——vector 总是"多备一点"容量，
//    避免每次追加都扩容。at(5) 越界抛出 std::out_of_range（异常消息里甚至写明了
//    5 >= 3），而 [] 不会检查——这就是"at() 带检查、[] 不带检查"的工程取舍：
//    性能敏感路径用 []，安全性敏感路径用 at()。
// 2. 扩容规律：capacity 序列 1→2→4→8→16→32，每次翻倍（GCC libstdc++ 实现；
//    MSVC 用 1.5 倍，libc++ 用 2 倍——翻倍因子是各实现自由选择的）。
//    第 3 个元素 push 时 capacity 从 2 跳到 4：先申请 4 个元素的新内存、把旧的
//    2 个元素搬过去，再写入第 3 个。这就是"扩容 = 申请 + 搬移 + 释放"三步。
//    翻倍的意义：扩容次数只有 O(log n) 次，搬移总量 ≈ 2×最终容量，摊到每次
//    push_back 上就是均摊 O(1)。
// 3. reserve 实测（本机）：1000 万次 push_back，无 reserve 170.656 ms、
//    有 reserve 120.393 ms，约慢 1.4 倍；更关键的是内存：无 reserve 最终
//    capacity = 16777216 = 2^24（10M 向上取整到 2 的幂），有 reserve 正好
//    10000000。按 int 4 字节算：无 reserve 占 64 MiB，有 reserve 占 38 MiB，
//    白白多占约 68% 内存。教训：能预知规模就 reserve，既省时间更省内存。
// 4. 迭代器基础：迭代器对 vector 来说就是"包装过的指针"，支持 *（解引用）、
//    ++（前进）、+n（O(1) 跳转，这是随机访问迭代器独有的能力）。用迭代器把
//    每个元素 +1 后正向输出 11..51，反向迭代器 rbegin/rend 输出 51..11——
//    同一份数据，两种遍历方向，代码零改动逻辑。
// 5. 迭代器失效（教学核心）：扩容前 data()=0x..94a0，扩容后 data()=0x..9fd0，
//    而旧迭代器 &*it 仍等于 0x..94a0——它指向的内存已被 free。此时 *it 是
//    未定义行为：可能读到被复用的堆内存（脏数据）、可能段错误。正确做法：
//    任何可能使容量变化或删除元素的操作之后，旧迭代器一律作废。
//    erase 的返回值和"先删后 ++"的 bug 相反：erase 返回被删元素的下一个
//    迭代器，所以循环里必须 `it = v.erase(it)`（或手动 ++it），结果把 10 个
//    数的偶数全部删掉，剩下 1 3 5 7 9。
// 6. C 数组互操作：C 数组 → vector 用 insert(begin, arr, arr+5)（数组名就是
//    指针，天然是迭代器）；vector → C 用 data()：v.data() == &v[0] 打印 1
//    （true），memcpy 把数据拷进 C 数组 buf，buf[2]=300 印证内容一致。
//    工程上 data()+size() 可以直接喂给 qsort、send()、glBufferData 等 C 接口。
// ============================================================================
