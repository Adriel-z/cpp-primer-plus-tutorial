/*
 * ============================================================
 * 03_移动语义与五法则.cpp —— 从三法则到五法则：让拷贝变"偷"
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 12 章 类和动态内存分配
 *   （注：本书在第 18 章才正式引入右值引用/移动语义；本文件夹按教学
 *   任务要求把它提前到三法则之后讲 —— 五法则 = 三法则 + 移动两件套，
 *   逻辑无缝衔接，且为第 18 章智能指针（unique_ptr）铺路。）
 * 学习目标：
 *   1. 右值引用 && 与 std::move：移动构造/移动赋值如何"偷"走资源
 *   2. 五法则（Rule of Five）完整实现：析构+拷贝×2+移动×2
 *   3. 性能实测：移动 vs 拷贝的真实耗时差距（10MB 字符串、4MB 容器）
 *   4. unique_ptr 预告：为什么它"不可拷贝、可移动"（删拷贝、留移动）
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 03_移动语义与五法则.cpp -o /tmp/c12_03.bin
 *   /tmp/c12_03.bin
 * ============================================================
 */
#include <iostream>   // std::cout
#include <iomanip>    // std::fixed / std::setprecision
#include <cstring>    // std::memcpy
#include <cstddef>    // size_t
#include <utility>    // std::move
#include <vector>     // std::vector
#include <string>     // std::string
#include <memory>     // std::unique_ptr
#include <chrono>     // std::chrono::steady_clock

// ================= 第 1 部分：五法则类 Buffer =================
// 一个管理堆内存的"缓冲区"类。五个特殊成员函数全写齐，就是五法则：
//   析构 + 拷贝构造/拷贝赋值 + 移动构造/移动赋值
class Buffer {
public:
    // ---- 构造函数：分配 n 字节（n=0 时不分配）----
    explicit Buffer(size_t n = 0) : n_(n) {
        data_ = n_ ? new unsigned char[n_] : nullptr;   // 0 字节 → nullptr
        std::cout << "  [构造] 分配 " << n_ << " 字节 @ "
                  << static_cast<const void*>(data_) << '\n';
    }
    // ---- 析构函数：释放堆内存 ----
    ~Buffer() {
        std::cout << "  [析构] 释放 @ " << static_cast<const void*>(data_) << '\n';
        delete[] data_;    // delete nullptr 是安全的：被搬空的对象析构时不崩
    }
    // ---- 拷贝构造：深拷贝（把字节全部复制一份，O(n)）----
    Buffer(const Buffer& other) : n_(other.n_) {
        data_ = n_ ? new unsigned char[n_] : nullptr;
        if (n_) {
            std::memcpy(data_, other.data_, n_);   // 复制 n_ 个字节
        }
        std::cout << "  [拷贝构造] 深拷贝 " << n_ << " 字节（源对象不受影响）\n";
    }
    // ---- 移动构造：偷指针 + 源置空（O(1)，不复制任何字节）----
    // noexcept 必须写：std::vector 扩容时只有 noexcept 的移动才被采用
    // （否则为保强异常安全退回拷贝构造）—— 第 2 部分实测证明
    Buffer(Buffer&& other) noexcept : data_(other.data_), n_(other.n_) {
        other.data_ = nullptr;   // 把源对象的指针"拿走"，源置空
        other.n_ = 0;
        std::cout << "  [移动构造] 偷走指针 @ " << static_cast<const void*>(data_)
                  << "，源对象已置空\n";
    }
    // ---- 拷贝赋值：深拷贝（先分配新、再释放旧，异常安全）----
    Buffer& operator=(const Buffer& other) {
        if (this != &other) {                     // 自赋值防护
            unsigned char* newData = other.n_ ? new unsigned char[other.n_] : nullptr;
            if (other.n_) {
                std::memcpy(newData, other.data_, other.n_);
            }
            delete[] data_;                       // 释放自己的旧内存
            data_ = newData;
            n_ = other.n_;
            std::cout << "  [拷贝赋值] 深拷贝 " << n_ << " 字节\n";
        }
        return *this;
    }
    // ---- 移动赋值：先释放自己的，再偷别人的 ----
    Buffer& operator=(Buffer&& other) noexcept {
        if (this != &other) {
            delete[] data_;                       // 先释放自己原有的内存
            data_ = other.data_;                  // 偷指针
            n_ = other.n_;
            other.data_ = nullptr;                // 源置空
            other.n_ = 0;
            std::cout << "  [移动赋值] 释放旧内存后偷走指针 @ "
                      << static_cast<const void*>(data_) << '\n';
        }
        return *this;
    }
    size_t size() const { return n_; }            // 当前字节数
private:
    unsigned char* data_;   // 堆内存指针（本对象独占所有权）
    size_t n_;              // 字节数
};

// ================= 第 2 部分：统计拷贝/移动次数的追踪类 =================
// 目的：用真实计数证明 "noexcept 移动" 让 vector 扩容全部走移动而非拷贝
class Tracker {
public:
    explicit Tracker(int id = 0) : id_(id) {}                     // 普通构造
    Tracker(const Tracker& other) : id_(other.id_) { ++copies; }  // 拷贝构造：计数
    Tracker(Tracker&& other) noexcept : id_(other.id_) { ++moves; } // 移动构造：计数
    Tracker& operator=(const Tracker&) = default;   // 本演示不用赋值，交给默认实现
    Tracker& operator=(Tracker&&) = default;
    static size_t copies;    // 拷贝构造总次数（静态成员，全类共享一份）
    static size_t moves;     // 移动构造总次数
private:
    int id_;                 // 编号（仅占位，本演示不读取）
};
size_t Tracker::copies = 0;  // 静态成员必须在类外定义
size_t Tracker::moves = 0;

// 按值传参：左值实参 → 拷贝构造；右值实参（std::move 的结果）→ 移动构造
void takeByValue(Buffer b) {
    std::cout << "    函数内收到 Buffer，size = " << b.size() << '\n';
}   // 函数返回时形参 b 析构

int main() {
    // ========== 第 1 部分：移动语义演示 ==========
    std::cout << "===== 1. 移动语义：左值拷贝、右值移动 =====\n";
    {
        Buffer big(1024);                    // 构造：堆上 1024 字节
        std::cout << "  --- 传左值 big：触发拷贝构造 ---\n";
        takeByValue(big);                    // 左值：调用者之后还要用 big，必须拷贝
        std::cout << "  --- 传 std::move(big)：触发移动构造 ---\n";
        takeByValue(std::move(big));         // std::move 本质是 static_cast<T&&> 的
                                             // 类型转换（零运行时开销），它告诉编译器：
                                             // "big 我不要了，可以偷"
        std::cout << "  move 之后 big.size() = " << big.size()
                  << " —— 源对象被搬空（合法但未指定的状态）\n";
    }   // big 析构：data_ 已是 nullptr，delete[] nullptr 安全 —— 移动+析构闭环

    // ========== 第 2 部分：noexcept 移动 vs vector 扩容 ==========
    std::cout << "\n===== 2. vector 扩容用移动还是拷贝？（noexcept 是关键） =====\n";
    {
        std::vector<Tracker> v;              // 空 vector
        for (int i = 0; i < 16; ++i) {
            v.push_back(Tracker(i));         // 临时对象（右值）→ 移动进 vector
        }                                    // 容量 1→2→4→8→16 共扩容 4 次，
                                             // 旧元素"搬家"也全走移动（noexcept）
        std::cout << "  16 次 push_back 临时对象：拷贝构造 " << Tracker::copies
                  << " 次，移动构造 " << Tracker::moves << " 次\n";
        std::cout << "  解析：拷贝 0 次 = 移动构造的 noexcept 生效；若去掉 "
                     "noexcept 重新编译，扩容会退回拷贝构造，copies 变为正数\n";
    }

    // ========== 第 3 部分：性能实测 —— 拷贝 vs 移动 ==========
    std::cout << "\n===== 3. 性能实测：拷贝 vs 移动（std::string / std::vector） =====\n";
    using Clock = std::chrono::steady_clock;  // 单调时钟，适合测量耗时
    const size_t N = 200;                     // 每项操作重复次数
    const size_t ONE_MB = 1'000'000;          // 1 MB（十进制）

    // --- 3.1 std::string：10 MB 大字符串 ---
    std::string big(10 * ONE_MB, 'x');        // 10 MB 字符串（内部是指针+长度+容量）
    std::string dest;                         // 目标字符串
    auto t0 = Clock::now();                   // 拷贝计时起点
    for (size_t i = 0; i < N; ++i) {
        dest = big;                           // 拷贝赋值：分配 + 复制全部 10 MB 字节
    }
    auto t1 = Clock::now();                   // 拷贝计时终点
    for (size_t i = 0; i < N; ++i) {
        dest = std::move(big);                // 移动：偷指针，O(1)，不碰数据
        big = std::move(dest);                // 再移回去，保证源始终是满的
    }                                         // 循环体 = 2 次移动
    auto t2 = Clock::now();                   // 移动计时终点
    double copyUs = std::chrono::duration<double, std::micro>(t1 - t0).count();
    double moveUs = std::chrono::duration<double, std::micro>(t2 - t1).count();
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "  string 10MB：拷贝 " << N << " 次共 " << copyUs << " µs"
              << "（" << copyUs / N << " µs/次）；"
              << "移动 " << (2 * N) << " 次共 " << moveUs << " µs"
              << "（" << moveUs / (2 * N) << " µs/次）\n";
    std::cout << std::setprecision(0);
    std::cout << "  移动比拷贝快约 " << (copyUs / N) / (moveUs / (2 * N)) << " 倍\n";

    // --- 3.2 std::vector<int>：4 MB（100 万个 int）---
    std::vector<int> bigv(ONE_MB, 7);         // 100 万个 int ≈ 4 MB
    std::vector<int> destv;
    auto t3 = Clock::now();
    for (size_t i = 0; i < N; ++i) {
        destv = bigv;                         // 拷贝：复制 400 万个字节
    }
    auto t4 = Clock::now();
    for (size_t i = 0; i < N; ++i) {
        destv = std::move(bigv);              // 移动：交换内部指针，O(1)
        bigv = std::move(destv);              // 移回去
    }
    auto t5 = Clock::now();
    double copyUs2 = std::chrono::duration<double, std::micro>(t4 - t3).count();
    double moveUs2 = std::chrono::duration<double, std::micro>(t5 - t4).count();
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "  vector<int> 4MB：拷贝 " << N << " 次共 " << copyUs2 << " µs"
              << "（" << copyUs2 / N << " µs/次）；"
              << "移动 " << (2 * N) << " 次共 " << moveUs2 << " µs"
              << "（" << moveUs2 / (2 * N) << " µs/次）\n";
    std::cout << std::setprecision(0);
    std::cout << "  移动比拷贝快约 " << (copyUs2 / N) / (moveUs2 / (2 * N)) << " 倍\n";

    // 防止编译器把"结果没被使用"的循环优化掉：打印校验和与大小
    // （big 在移动循环后仍持有全部数据 —— 移动只是换了主人，数据没丢）
    volatile unsigned long sum = 0;           // volatile：强制真实读写，禁止优化
    for (size_t i = 0; i < big.size(); i += 4096) {
        sum += static_cast<unsigned char>(big[i]);
    }
    for (size_t i = 0; i < bigv.size(); i += 4096) {
        sum += static_cast<unsigned>(bigv[i]);
    }
    std::cout << "  校验和 = " << sum << "，big.size() = " << big.size()
              << "，bigv.size() = " << bigv.size() << "（数据确实被反复搬动过）\n";

    // ========== 第 4 部分：unique_ptr 预告 ==========
    std::cout << "\n===== 4. unique_ptr 预告：不可拷贝、可移动 =====\n";
    // unique_ptr 的源码本质就是五法则的"移动版"：拷贝构造/赋值被 delete，
    // 只保留移动构造/赋值 —— 独占所有权（unique）由此而来：
    //   unique_ptr(const unique_ptr&) = delete;        // 拷贝：禁止
    //   unique_ptr(unique_ptr&&) noexcept;             // 移动：允许
    std::unique_ptr<int> up(new int(42));     // 独占一个堆 int
    // std::unique_ptr<int> up2 = up;         // ❌ 编译错误：拷贝构造被删除
    std::unique_ptr<int> up2 = std::move(up); // ✅ 移动：所有权转移
    std::cout << "  up 移动后为空：" << (up == nullptr)
              << "（1=true），up2 持有对象：*up2 = " << *up2 << '\n';
    std::cout << "  这正是 18-C++新标准 智能指针的底层原理：删拷贝、留移动。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：
   g++ -std=c++17 -Wall -Wextra -pedantic 03_移动语义与五法则.cpp -o /tmp/c12_03.bin
   （零警告通过；另以 -O2 重编译做对照测量，见下文"优化对照"）
   运行输出（本机实测；耗时为真实测量值，每次运行略有波动）：
   ===== 1. 移动语义：左值拷贝、右值移动 =====
     [构造] 分配 1024 字节 @ 0x5b086b8c9030
     --- 传左值 big：触发拷贝构造 ---
     [拷贝构造] 深拷贝 1024 字节（源对象不受影响）
       函数内收到 Buffer，size = 1024
     [析构] 释放 @ 0x5b086b8c9440
     --- 传 std::move(big)：触发移动构造 ---
     [移动构造] 偷走指针 @ 0x5b086b8c9030，源对象已置空
       函数内收到 Buffer，size = 1024
     [析构] 释放 @ 0x5b086b8c9030
     move 之后 big.size() = 0 —— 源对象被搬空（合法但未指定的状态）
     [析构] 释放 @ 0

   ===== 2. vector 扩容用移动还是拷贝？（noexcept 是关键） =====
     16 次 push_back 临时对象：拷贝构造 0 次，移动构造 31 次
     解析：拷贝 0 次 = 移动构造的 noexcept 生效；若去掉 noexcept 重新编译，
     扩容会退回拷贝构造，copies 变为正数

   ===== 3. 性能实测：拷贝 vs 移动（std::string / std::vector） =====
     string 10MB：拷贝 200 次共 368990.656 µs（1844.953 µs/次）；移动 400 次共 27.597 µs（0.069 µs/次）
     移动比拷贝快约 26741 倍
     vector<int> 4MB：拷贝 200 次共 83502.619 µs（417.513 µs/次）；移动 400 次共 267.741 µs（0.669 µs/次）
     移动比拷贝快约 624 倍
     校验和 = 294755，big.size() = 10000000，bigv.size() = 1000000（数据确实被反复搬动过）

   ===== 4. unique_ptr 预告：不可拷贝、可移动 =====
     up 移动后为空：1（1=true），up2 持有对象：*up2 = 42
     这正是 18-C++新标准 智能指针的底层原理：删拷贝、留移动。

   逐行解析（结合知识点）：
   - 第 1 部分：传左值 big 时打印 [拷贝构造]，源地址 0x...9030 与副本地址
     0x...9440 是两块独立内存；传 std::move(big) 时打印 [移动构造] "偷走指针
     @ 0x...9030" —— 移动构造没有复制任何字节，直接把源对象的指针据为己有，
     再把源置空。所以 move 之后 big.size() = 0；big 析构时 data_ 为 nullptr，
     打印 [析构] 释放 @ 0，delete nullptr 安全 —— 移动+析构形成闭环。
   - std::move 到底是什么：它只是 static_cast<T&&> 的语法糖，本身不搬任何
     东西；真正干活的是"以右值引用为参数"的移动构造/移动赋值。是否调用移动
     取决于实参是左值还是右值 —— 这就是"值类别（value category）"的实战意义。
   - 第 2 部分：16 次 push_back 临时对象，拷贝 0 次、移动 31 次（= 16 次
     入栈移动 + 15 次扩容搬移：容量 1→2 搬 1 个、2→4 搬 2 个、4→8 搬 4 个、
     8→16 搬 8 个，1+2+4+8=15）。若移动构造不带 noexcept，vector 扩容时为
     保证强异常安全（搬一半抛异常还能回滚）会退回拷贝构造，copies 将变成正数
     —— 这是 C++ 标准库对 noexcept 的硬性依赖，也是面试高频考点。
   - 第 3 部分：10MB 字符串拷贝 1845 µs/次，移动 0.069 µs/次，快约 26741 倍；
     4MB 容器拷贝 417.5 µs/次 vs 移动 0.669 µs/次，快约 624 倍。拷贝是 O(n)
     （要 new 一块新内存 + memcpy 全部字节），移动是 O(1)（只交换指针+长度）。
     数据量越大、拷贝越昂贵，移动的优势越明显 —— 这正是 std::vector、
     std::string 等在函数间传递大对象时的性能基石。
   - 第 4 部分：unique_ptr 拷贝被 delete（编译期就拒绝"两个指针管理同一块
     内存"），但移动合法 —— 移动把所有权交给新主人，源自动变空。这就是
     "独占所有权"的实现机制，第 18 章智能指针的核心铺垫。

   优化对照（-O2 下同一份代码的实测；真实项目以 -O2 为准）：
   g++ -std=c++17 -O2 -Wall -Wextra -pedantic 03_移动语义与五法则.cpp -o /tmp/c12_03_O2.bin
   string 10MB：拷贝 200 次共 298694.004 µs（1493.470 µs/次）；移动 400 次共 0.970 µs（0.002 µs/次）
   移动比拷贝快约 615864 倍
   vector<int> 4MB：拷贝 200 次共 82100.502 µs（410.503 µs/次）；移动 400 次共 441.271 µs（1.103 µs/次）
   移动比拷贝快约 372 倍
   结论不变：移动比拷贝快 2~5 个数量级。-O2 下移动的"每操作耗时"已低至
   纳秒级（0.002 µs ≈ 2 ns），接近 steady_clock 的测量噪声下限，比值数字
   波动大（615864 倍）不代表真实差距有那么精确 —— 教学上应记住量级结论：
   拷贝 O(n) vs 移动 O(1)，越大越悬殊。 */