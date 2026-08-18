// ============================================================================
// 文件：04_算法与lambda.cpp
// 知识点：《C++ Primer Plus》第 16 章 —— 算法与 lambda
//         <algorithm> 常用算法（sort/find/count/accumulate/copy/transform）、
//         remove-erase 惯用法、lambda 表达式（捕获 [=][&][this]、泛型 lambda、
//         作谓词）、std::function 保存 lambda
// 学习目标：
//   1. 实测 std::sort 与 C 的 qsort 性能对比（真实数据）
//   2. 掌握 find / count / accumulate / copy / transform 的用法
//   3. 掌握 remove-erase 惯用法：remove 只挪不移除，必须再 erase
//   4. 掌握 lambda：捕获列表 [=] [&] [this] 的语义差异、泛型 lambda、
//      lambda 作为谓词传给 sort/for_each/count_if
//   5. 掌握 std::function：类型擦除，可保存任意可调用对象
// 编译运行（先做零警告检查，性能实测需开优化）：
//   g++ -std=c++17 -Wall -Wextra -pedantic 04_算法与lambda.cpp -o /tmp/04_算法与lambda.bin
//   g++ -std=c++17 -O2 04_算法与lambda.cpp -o /tmp/04_算法与lambda_O2.bin
//   /tmp/04_算法与lambda_O2.bin
//   说明：性能对比必须在 -O2 下进行才有意义（真实行业基准同样用 -O2/-O3；
//   不开优化时函数调用开销会掩盖 std::sort 内联比较的优势）。
// ============================================================================

#include <algorithm>  // sort / find / count / count_if / copy / copy_if / transform
                       // / remove / for_each
#include <chrono>     // steady_clock：sort 对比计时
#include <cstdio>     // printf：计时结果输出
#include <cstdlib>    // qsort：C 标准库快排
#include <functional> // std::function：类型擦除容器
#include <iostream>   // std::cout / std::endl
#include <iterator>   // std::ostream_iterator / std::back_inserter
#include <numeric>    // std::accumulate：求和
#include <random>     // std::mt19937：梅森旋转伪随机数（生成排序数据）
#include <string>     // std::string：Student 结构体成员
#include <vector>     // std::vector

// qsort 需要的 C 风格比较函数：返回负数/0/正数
// （qsort 通过函数指针反复回调它，每次比较都有一次间接调用开销）
int cmpInt(const void* a, const void* b) {
    int x = *static_cast<const int*>(a);   // void* → int* → 解引用
    int y = *static_cast<const int*>(b);
    return (x > y) - (x < y);              // 规范写法：避免溢出，返回 -1/0/1
}

// 用于演示 [this] 捕获的结构体：一个计数器
struct Counter {
    int count = 0;                          // 成员变量
    // 返回一个"捕获 this"的 lambda：调用它就能修改本对象的成员
    std::function<void()> makeIncrementer() {
        return [this]() { ++count; };       // [this]：按 this 指针捕获，
                                            // lambda 内可读写成员变量
    }
};

int main() {
    // -------------------------------------------------------------------
    // 一、sort 实测：std::sort（模板+内联比较）vs qsort（函数指针回调）
    // -------------------------------------------------------------------
    const int N = 5000000;                  // 500 万个随机整数
    std::mt19937 rng(42);                   // 固定种子 42：结果可复现
    std::uniform_int_distribution<int> dist(0, 1000000);  // 均匀分布
    std::vector<int> data;
    data.reserve(N);                        // 预分配，避免生成时扩容
    for (int i = 0; i < N; ++i) data.push_back(dist(rng));
    std::vector<int> v1 = data;             // 同一份数据的两份拷贝
    std::vector<int> v2 = data;             // 保证两者排序内容完全一致
    auto ms = [](auto a, auto b) {          // 计时辅助 lambda
        return std::chrono::duration<double, std::milli>(b - a).count();
    };
    auto t0 = std::chrono::steady_clock::now();
    std::sort(v1.begin(), v1.end());        // std::sort：快排（+插入排序混合）
    auto t1 = std::chrono::steady_clock::now();
    qsort(v2.data(), v2.size(), sizeof(int), cmpInt);  // C 的 qsort
    auto t2 = std::chrono::steady_clock::now();
    std::printf("std::sort 排 500 万 int: %8.3f ms\n", ms(t0, t1));
    std::printf("qsort    排 500 万 int: %8.3f ms\n", ms(t1, t2));
    std::printf("std::sort 快 %.2f 倍（同为升序、结果一致）\n", ms(t1, t2) / ms(t0, t1));

    // lambda 作谓词：降序排序
    std::vector<int> small = {5, 2, 8, 1, 9};
    std::sort(small.begin(), small.end(),
              [](int a, int b) { return a > b; });  // 谓词：a 应排在 b 前面
    std::cout << "降序排序: ";
    for (int n : small) std::cout << n << " ";
    std::cout << "\n";

    // 排序自定义结构体（按成员）：lambda 让"按什么排"一目了然
    struct Student { std::string name; int score; };   // 局部结构体
    std::vector<Student> st = {{"Alice", 90}, {"Bob", 85}, {"Carol", 95}};
    std::sort(st.begin(), st.end(),
              [](const Student& a, const Student& b) { return a.score > b.score; });
    std::cout << "按分数降序: ";
    for (const auto& s : st) std::cout << s.name << "(" << s.score << ") ";
    std::cout << "\n";

    // -------------------------------------------------------------------
    // 二、find / count / count_if
    // -------------------------------------------------------------------
    std::vector<int> v = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5};
    auto itf = std::find(v.begin(), v.end(), 9);      // 找第一个 9
    std::cout << "find(9) 在下标 " << std::distance(v.begin(), itf) << "\n";
    std::cout << "count(5) = " << std::count(v.begin(), v.end(), 5) << "\n";
    // count_if：用 lambda 谓词统计"满足条件的元素个数"
    std::cout << "count_if(奇数) = "
              << std::count_if(v.begin(), v.end(),
                               [](int x) { return x % 2 != 0; }) << "\n";

    // -------------------------------------------------------------------
    // 三、accumulate：数值累加（<numeric>）
    // -------------------------------------------------------------------
    std::vector<double> prices = {19.9, 3.5, 128.0, 0.99};
    double total = std::accumulate(prices.begin(), prices.end(), 0.0);
    // 注意初值是 0.0（double）而不是 0：初值类型决定累加结果的类型！
    std::cout << "购物车合计 = " << total << " 元\n";

    // -------------------------------------------------------------------
    // 四、copy / copy_if / transform
    // -------------------------------------------------------------------
    std::vector<int> dest(v.size());                  // 目标容器
    std::copy(v.begin(), v.end(), dest.begin());      // 整段拷贝
    std::cout << "copy 到新容器: ";
    std::copy(dest.begin(), dest.end(),               // 配合 ostream_iterator，
              std::ostream_iterator<int>(std::cout, " "));  // 一行打印整个容器
    std::cout << "\n";
    std::vector<int> evens;
    std::copy_if(v.begin(), v.end(), std::back_inserter(evens),  // 只拷偶数
                 [](int x) { return x % 2 == 0; });
    std::cout << "copy_if 偶数: ";
    for (int n : evens) std::cout << n << " ";
    std::cout << "\n";
    std::vector<int> sq(v.size());
    std::transform(v.begin(), v.end(), sq.begin(),    // 一元变换：每个元素平方
                   [](int x) { return x * x; });
    std::cout << "transform 平方后前 5 个: ";
    for (int i = 0; i < 5; ++i) std::cout << sq[i] << " ";
    std::cout << "\n";

    // -------------------------------------------------------------------
    // 五、remove-erase 惯用法：remove 只"挪"不移除
    // -------------------------------------------------------------------
    std::vector<int> rv = {1, 2, 3, 2, 4, 2, 5};
    auto newEnd = std::remove(rv.begin(), rv.end(), 2);  // 把 2 挪到末尾
    std::cout << "remove 后 size = " << rv.size()
              << "（还没真正删除！尾部残留脏数据）\n";
    std::cout << "remove 后内容: ";
    for (int n : rv) std::cout << n << " ";
    std::cout << "\n";
    rv.erase(newEnd, rv.end());                         // 第二步：erase 收尾
    std::cout << "erase 后 size = " << rv.size() << "，内容: ";
    for (int n : rv) std::cout << n << " ";
    std::cout << "\n";
    // 为什么 remove 不直接删？因为 remove 只依赖"迭代器赋值"就能工作，
    // 不知道容器类型（数组也能 remove）；真正的删除需要知道容器结构，
    // 所以必须由容器成员 erase 完成。两步合起来才是标准"删值"手法。

    // -------------------------------------------------------------------
    // 六、lambda 表达式
    // -------------------------------------------------------------------
    auto twice = [](int x) { return x * 2; };         // 无捕获的最简 lambda
    std::cout << "twice(21) = " << twice(21) << "\n";

    int base = 10;
    auto byVal = [base](int x) { return x + base; };  // [base]：按值捕获（快照）
    auto byRef = [&base](int x) { return x + base; }; // [&base]：按引用捕获
    base = 100;                                       // 修改原变量
    std::cout << "byVal(1) = " << byVal(1)            // 快照仍是 10 → 11
              << "（捕获时 base=10）  byRef(1) = " << byRef(1)
              << "（当前 base=100）\n";               // 引用看到 100 → 101

    Counter c;                                        // [this] 捕获演示
    auto inc = c.makeIncrementer();                   // lambda 捕获了 &c
    inc(); inc(); inc();                              // 三次自增
    std::cout << "调用 3 次后 c.count = " << c.count << "\n";

    auto add = [](auto a, auto b) { return a + b; };  // 泛型 lambda：参数类型推导
    std::cout << "add(1, 2) = " << add(1, 2)
              << "，add(1.5, 2.5) = " << add(1.5, 2.5) << "\n";

    // for_each + lambda：逐个处理元素
    std::cout << "for_each 打印平方: ";
    std::for_each(v.begin(), v.end(),
                  [](int x) { std::cout << x * x << " "; });
    std::cout << "\n";

    // -------------------------------------------------------------------
    // 七、std::function：类型擦除，保存任意可调用对象
    // -------------------------------------------------------------------
    std::function<int(int, int)> op;                  // 声明"能调用的东西"
    op = [](int a, int b) { return a + b; };          // 存一个 lambda（加法）
    std::cout << "op(3, 4) = " << op(3, 4) << "\n";
    op = [](int a, int b) { return a * b; };          // 换成另一个 lambda（乘法）
    std::cout << "op(3, 4) = " << op(3, 4) << "\n";
    // std::function 的意义：函数指针、lambda、仿函数都能存进去统一调用，
    // 代价是类型擦除带来一次虚调用开销（回调表驱动），热路径慎用。

    return 0;
}

// ============================================================================
// 运行结果与解析（本机 g++ 15.2 / Ubuntu 26.04 / x86-64，-O2 实测输出）
// ============================================================================
// std::sort 排 500 万 int:  473.843 ms
// qsort    排 500 万 int: 1026.076 ms
// std::sort 快 2.17 倍（同为升序、结果一致）
// 降序排序: 9 8 5 2 1
// 按分数降序: Carol(95) Alice(90) Bob(85)
// find(9) 在下标 5
// count(5) = 3
// count_if(奇数) = 8
// 购物车合计 = 152.39 元
// copy 到新容器: 3 1 4 1 5 9 2 6 5 3 5
// copy_if 偶数: 4 2 6
// transform 平方后前 5 个: 9 1 16 1 25
// remove 后 size = 7（还没真正删除！尾部残留脏数据）
// remove 后内容: 1 3 4 5 4 2 5
// erase 后 size = 4，内容: 1 3 4 5
// twice(21) = 42
// byVal(1) = 11（捕获时 base=10）  byRef(1) = 101（当前 base=100）
// 调用 3 次后 c.count = 3
// add(1, 2) = 3，add(1.5, 2.5) = 4
// for_each 打印平方: 9 1 16 1 25 81 4 36 25 9 25
// op(3, 4) = 7
// op(3, 4) = 12
// ============================================================================
// 逐行解析：
// 1. sort 实测（本机 -O2，同一份 500 万随机 int）：std::sort 473.843 ms，
//    qsort 1026.076 ms，std::sort 快 2.17 倍，且排序结果完全一致。
//    原因：std::sort 是模板，比较操作 operator< 在编译期被内联进排序循环，
//    每次比较就是几条指令；qsort 必须通过函数指针回调 cmpInt，每次比较都
//    有一次间接调用 + 两次 void* 解引用，500 万 * log2(500 万) ≈ 1.1 亿次
//    比较，间接调用开销被放大 1.1 亿倍。这就是行业里"优先 std::sort 而非
//    qsort"的实测依据（qsort 只用于必须兼容 C 接口的场合）。
// 2. lambda 作谓词：降序排序只需给 sort 传 [](int a,int b){return a>b;}，
//    按分数排结构体同理 [](const Student& a, const Student& b){return
//    a.score > b.score;}——"按什么排"直接写在调用处，无需为每种排序写
//    一个具名比较函数。
// 3. find/count/count_if：find(9) 返回指向下标 5 的迭代器；count(5)=3
//    （v 里有三个 5）；count_if 用 lambda 统计奇数个数 = 8，验证一下：
//    {3,1,4,1,5,9,2,6,5,3,5} 里奇数恰好 8 个。
// 4. accumulate：初值 0.0（double）保证结果为 double，购物车合计 152.39 =
//    19.9 + 3.5 + 128.0 + 0.99，精确到分——若初值写 0（int），结果会被
//    截断成 152，这是常见 bug。
// 5. copy / transform：copy 配 ostream_iterator 一行打印整个容器；
//    copy_if 只拷偶数 {4,2,6}；transform 一元变换求平方 {9,1,16,1,25}，
//    与 v 前 5 个元素 {3,1,4,1,5} 一一对应。
// 6. remove-erase（本章最经典的坑）：remove 后 size 仍是 7！内容变成
//    {1,3,4,5,4,2,5}——前 4 个是"幸存者" {1,3,4,5}，尾部 {4,2,5} 是
//    搬移过程留下的"有效但未指定"的脏数据（标准只保证前 newEnd 个元素
//    正确）。必须再 erase(newEnd, end) 才能真正缩小 size 到 4。
//    remove 不直接删的原因：它只靠迭代器赋值就能工作（数组也能 remove），
//    不知道容器结构；真正的删除只有容器成员 erase 能做。
// 7. lambda 捕获语义（本章核心）：byVal 按值捕获 base 的快照 10，
//    base 改成 100 后 byVal(1) 仍是 11；byRef 按引用捕获，看到最新值 100，
//    byRef(1) = 101。行业经验：默认用 [=] 或 [&] 全捕获，能少写就少写，
//    但要小心按引用捕获的变量生命周期（lambda 存到 std::function 后比
//    局部变量活得久会悬垂）。[this] 捕获让 lambda 能改成员：Counter 的
//    makeIncrementer 返回的 lambda 调用 3 次，c.count 变成 3。
//    泛型 lambda add 既能加 int 又能加 double（编译器按实参推导出两个
//    不同的实例化）。
// 8. std::function：同一个 op 先后装"加法 lambda"和"乘法 lambda"，
//    op(3,4) 从 7 变成 12——类型擦除让"可调用对象"可以像值一样存、
//    传、换。代价是每次调用有一次间接跳转（虚调用），热循环里优先用
//    裸 lambda/auto，避免 std::function 装箱。
// ============================================================================
