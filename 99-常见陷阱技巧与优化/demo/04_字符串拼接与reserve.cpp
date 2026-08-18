// ============================================================================
// 文件：04_字符串拼接与reserve.cpp
// 知识点：经验库 99 —— 04_性能优化.md 的实测二：字符串拼接的 O(n²) 陷阱、
//         std::string/std::vector 的 reserve 预分配收益
// 学习目标：
//   1. 实测 s = s + c 与 s += c 的天壤之别，理解"临时对象"的成本
//   2. 实测 reserve 预分配对 vector 扩容搬家的消除效果
//   3. 掌握"先 reserve 再批量填充"的工程习惯
// 编译运行（零警告；性能对比必须在 -O2 下才有意义）：
//   g++ -std=c++17 -O2 -Wall -Wextra -pedantic 04_字符串拼接与reserve.cpp -o /tmp/04_string.bin
//   /tmp/04_string.bin
// ============================================================================
#include <iostream>   // std::cout：输出
#include <string>     // std::string：动态字符串（主角）
#include <vector>     // std::vector：动态数组（第二节主角）
#include <chrono>     // std::chrono::steady_clock：高精度计时
#include <algorithm>  // std::min：取多轮测量最小值

// 计时助手：重复 3 次取最快（与 03 号基准相同的套路，预热 + 抗噪）
template <typename F>
double timeit(F&& func) {
    double best = 1e18;                    // 初始化为极大值
    for (int rep = 0; rep < 3; ++rep) {    // 重复 3 次
        auto t0 = std::chrono::steady_clock::now();   // 起点
        func();                            // 执行被测代码
        auto t1 = std::chrono::steady_clock::now();   // 终点
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        best = std::min(best, ms);         // 保留最快的一次
    }
    return best;                           // 返回最快耗时（毫秒）
}

// 对字符串内容算一个"弱校验和"：把每个字符的码点累加取模。
// 目的：让构建好的字符串"有使用者"，防止编译器把整段构建代码优化删掉
unsigned long checksum(const std::string& s) {
    unsigned long sum = 0;                 // 校验和累加器
    for (char ch : s) sum = (sum * 131 + static_cast<unsigned char>(ch)) % 1000000007UL;
    return sum;                            // 返回校验和
}

int main() {
    std::cout << "=== 字符串拼接与 reserve 性能实测（-O2，3 次取最快）===\n\n";
    const int N = 50'000;                  // 拼接 5 万个字符

    // ------------------------------------------------------------------
    // 第 1 节：s = s + c  vs  s += c  vs  reserve + s += c
    // ------------------------------------------------------------------
    // ① 错误写法 s = s + c：每轮都要"拷贝 s 的全部内容 + 1 个字符"构造一个
    //    临时 string，再把临时对象整体拷贝/移动给 s。第 i 轮拷贝 i 个字符，
    //    总拷贝量 Σi = N²/2 = 12.5 亿字符（O(n²)！），还要分配 N 次临时内存
    double t1 = timeit([&] {
        std::string s;                     // 空字符串
        for (int i = 0; i < N; ++i) {
            s = s + 'x';                   // 每轮：构造临时串（拷 s）+ 追加 1 字符
        }
        volatile unsigned long c = checksum(s);   // 使用结果（volatile 防优化）
        (void)c;                           // 抑制"未使用"告警
    });

    // ② 正确写法 s += c：operator+= 直接在当前缓冲区末尾追加，容量不够才扩容
    //    （翻倍扩容，均摊 O(1)）。总拷贝量只有扩容时的 Σ2^k ≈ 2N = 10 万字符
    double t2 = timeit([&] {
        std::string s;
        for (int i = 0; i < N; ++i) {
            s += 'x';                      // 就地追加，无临时对象
        }
        volatile unsigned long c = checksum(s);
        (void)c;
    });

    // ③ 最优写法：reserve 预分配 + s += c——连扩容搬家都省了，一次分配到底
    double t3 = timeit([&] {
        std::string s;
        s.reserve(N);                      // 提前申请 N 个字符的容量（只分配一次）
        for (int i = 0; i < N; ++i) {
            s += 'x';
        }
        volatile unsigned long c = checksum(s);
        (void)c;
    });

    std::cout << "第1节 拼接 " << N << " 个字符：\n";
    std::cout << "  ① s = s + c（O(n²)临时对象）: " << t1 << " ms\n";
    std::cout << "  ② s += c（就地追加）          : " << t2 << " ms"
              << "（比①快 " << (t1 / t2) << " 倍）\n";
    std::cout << "  ③ reserve + s += c（零搬家）  : " << t3 << " ms"
              << "（比①快 " << (t1 / t3) << " 倍，比②快 " << (t2 / t3) << " 倍）\n\n";

    // ------------------------------------------------------------------
    // 第 2 节：vector push_back 500 万个 int：reserve vs 不 reserve
    // ------------------------------------------------------------------
    const int M = 5'000'000;               // 500 万个元素
    double t4 = timeit([&] {
        std::vector<int> v;                // 不预分配：容量 1→2→4→...→2^23，
        for (int i = 0; i < M; ++i) {      // 共约 22 次扩容搬家，
            v.push_back(i);                // 总拷贝量 ≈ 2M 个 int = 40 MB
        }
        volatile unsigned long long sum = 0;
        for (int x : v) sum += x;          // 遍历求和，让 v 有使用者
        (void)sum;
    });
    double t5 = timeit([&] {
        std::vector<int> v;
        v.reserve(M);                      // 一次分配 5e6×4 = 20 MB，全程零搬家
        for (int i = 0; i < M; ++i) {
            v.push_back(i);
        }
        volatile unsigned long long sum = 0;
        for (int x : v) sum += x;
        (void)sum;
    });
    std::cout << "第2节 向 vector 压入 " << M << " 个 int：\n";
    std::cout << "  ④ 不 reserve（约 22 次扩容搬家）: " << t4 << " ms\n";
    std::cout << "  ⑤ 先 reserve（一次分配）         : " << t5 << " ms"
              << "（快 " << (t4 / t5) << " 倍）\n";
    std::cout << "\n结论与解析见 04_性能优化.md；本机 Ubuntu 26.04 / g++ 15.2 / x86-64\n";
    return 0;                              // 正常结束
}
// ============================================================================
// 运行结果与解析（真实运行输出，2026 实测，Ubuntu 26.04 / g++ 15.2 / x86-64）：
// ----------------------------------------------------------------------------
// === 字符串拼接与 reserve 性能实测（-O2，3 次取最快）===
//
// 第1节 拼接 50000 个字符：
//   ① s = s + c（O(n²)临时对象）: 34.6689 ms
//   ② s += c（就地追加）          : 0.322188 ms（比①快 107.604 倍）
//   ③ reserve + s += c（零搬家）  : 0.301482 ms（比①快 114.995 倍，比②快 1.06868 倍）
//
// 第2节 向 vector 压入 5000000 个 int：
//   ④ 不 reserve（约 22 次扩容搬家）: 48.5367 ms
//   ⑤ 先 reserve（一次分配）         : 15.6438 ms（快 3.10262 倍）
// ----------------------------------------------------------------------------
// 逐行解析：
// 1. 第 1 节 ① 与 ② 的对比是本节核心：同为"拼接 5 万个字符"，s = s + c
//    耗时 34.67ms，s += c 耗时 0.32ms，差距 107.6 倍！原因：①每轮构造
//    一个临时 string（要拷贝当前全部内容），总拷贝量 Σi ≈ N²/2 = 12.5 亿
//    字符，且伴随 5 万次小内存分配；②直接往缓冲区末尾写，容量翻倍扩容
//    均摊 O(1)，总拷贝量仅约 2N = 10 万字符——工作量差 12500 倍，实测耗时
//    差 107.6 倍（剩余差距被分配器/缓存等开销吸收），印证 O(n²) 与 O(n)
//    的复杂度差距。真实工程里 s = s + c 出现在循环里就是"日志拼接越拼越
//    慢"的元凶，代码审查第一眼就该抓它。
// 2. ③ reserve + += 比 ② 快 1.07 倍（0.301ms vs 0.322ms）：省掉的是约 16 次
//    扩容分配与搬家。1.07 倍看似不大，是因为 5 万字符太小、容量翻倍本身
//    均摊成本就低；如果拼接百万级字符串或用重拷贝类型，差距会显著放大。
// 3. 第 2 节 ④ vs ⑤：500 万个 int，不 reserve 要经历约 22 次扩容（容量按
//    2 的幂翻倍），累计搬运约 2×500 万 = 1000 万个 int（40MB），外加 22 次
//    堆分配；reserve 一次分配 20MB 后全程零搬家，耗时 48.54ms → 15.64ms，
//    快 3.10 倍。若元素是 string 等"重拷贝"类型，差距会大得多（几十倍），
//    因为每次搬家都要逐个拷贝/移动整个元素。
// 4. 两个细节也是知识点：① 用 volatile 包装校验和是为了让构建结果"有使用
//    者"，否则 -O2 发现结果没人用会把整段构建代码删掉（测出 0ms 假数据）；
//    ② 计时重复 3 次取最快，规避系统噪声与 CPU 频率爬升。
// ============================================================================
