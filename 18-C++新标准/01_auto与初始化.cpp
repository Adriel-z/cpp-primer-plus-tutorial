/*
 * ============================================================
 * 01_auto与初始化.cpp —— 打字革命：auto、列表初始化、nullptr 与结构化绑定
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 18 章《探讨 C++ 新标准》
 *              —— C++11/17 核心语言特性（全书"现代化收尾"的第一站）
 * 学习目标：
 *   1. auto 类型推导：必须初始化；推导会丢掉引用与顶层 const，
 *      需要 auto& / const auto& 显式保留
 *   2. 列表初始化 {}：拒绝窄化转换（narrowing），类型安全的新防线
 *   3. nullptr：比 NULL 更类型安全的空指针（NULL 本质是整数 0）
 *   4. 结构化绑定 auto [a, b] = ...：一次解包 pair / 数组 / map 元素
 *   5. 范围 for + auto：遍历容器时"几乎不用写类型名"
 *   6. using 类型别名：比 typedef 更强（支持别名模板）
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 01_auto与初始化.cpp -o /tmp/a01
 *   /tmp/a01
 * ============================================================
 */
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <utility>      // std::pair
#include <type_traits>  // std::is_const_v / std::is_reference_v / std::remove_reference_t
#include <typeinfo>     // typeid(...).name()

// 别名模板必须写在命名空间作用域（模板不能在函数内部定义）：
// using 别名相比 typedef 的关键优势就在这里 —— typedef 做不到"模板别名"
template <typename T>
using Vec = std::vector<T>;   // 从此 Vec<T> 就是 std::vector<T>

// 两个重载函数：用来证明 nullptr 能"精准选择指针版本"，而 NULL 会引发编译歧义
void which(int) {
    std::cout << "    被调用的是 which(int) —— 整数版本\n";
}
void which(void*) {
    std::cout << "    被调用的是 which(void*) —— 指针版本\n";
}

int main() {
    std::cout << "========== 1. auto：让编译器替你写类型 ==========\n";
    // C++ Core Guidelines（Stroustrup & Sutter 发起）ES.11：
    // "Use auto to avoid redundant repetition of type names"（用 auto 避免重复书写类型名），
    // 行业共识是现代 C++ 风格"几乎不用写类型名"——类型交给编译器推导。
    auto x = 42;                          // 42 是 int，x 推导为 int
    std::cout << "auto x = 42 → " << x << "（typeid 显示底层类型为 " << typeid(x).name() << "）\n";

    // 铁律①：auto 必须有初始化器——没有初始化器就无从推导。
    // auto y;   // 编译错误！g++ 15.2 实测：
    //           // error: declaration of 'auto y' has no initializer

    // 铁律②：推导会丢弃"引用"和"顶层 const"——新手最常踩的坑。
    const int ci = 100;                   // ci 是 const int（顶层 const：变量本身不可改）
    auto a = ci;                          // 推导为 int：const 被丢掉了
    std::cout << "const int ci = 100; auto a = ci;\n"
              << "    a 是 const 吗？" << std::boolalpha
              << std::is_const_v<decltype(a)> << "（const 被丢弃！）\n";
    auto& ra = ci;                        // auto& 显式声明引用，const 得以保留（ra 是 const int&）
    std::cout << "auto& ra = ci;\n"
              << "    ra 是引用吗？" << std::is_reference_v<decltype(ra)>
              << "；去掉引用后是 const 吗？"
              << std::is_const_v<std::remove_reference_t<decltype(ra)>> << '\n';
    const auto& cra = ci;                 // const auto& 最保险：无论右侧是什么，都得到"只读引用"零拷贝
    std::cout << "const auto& cra = ci;  → 是 const 引用："
              << std::is_const_v<std::remove_reference_t<decltype(cra)>> << '\n';

    // 经典场景：迭代器类型名又长又绕，auto 一把梭
    std::map<std::string, int> scores{{"Alice", 95}, {"Bob", 87}, {"Cara", 91}};
    std::map<std::string, int>::const_iterator it0 = scores.begin();  // 老写法：类型名 40+ 字符
    auto it1 = scores.begin();                                        // 新写法：auto 搞定
    std::cout << "auto it = scores.begin() → 首元素是 {" << it1->first << ", "
              << it1->second << "}；it0 == it1 吗？" << (it0 == it1)
              << "（两者是同一个类型，auto 只是替你省了打字）\n";

    std::cout << "\n========== 2. 列表初始化 {}：拒绝窄化转换 ==========\n";
    int n{42};                            // {} 语法：C++11 起推荐的统一初始化方式
    int zero{};                           // 空 {}：对内置类型做"零初始化"
    std::cout << "int n{42} = " << n << "；int zero{} = " << zero
              << "（{} 自动零初始化，不会残留垃圾值）\n";

    double d = 3.14159;
    // int bad{d};   // 编译错误！double → int 会截断小数，属于"窄化转换"（narrowing），
    //                // {} 初始化直接拒绝。g++ 15.2 实测：
    //                // error: narrowing conversion of 'd' from 'double' to 'int'
    int legacy = d;                       // 老式 = 却能编译：静默截断，C 语言遗留隐患
    std::cout << "int legacy = d; → " << legacy
              << "（老式 = 允许窄化，3.14159 被静默截断成 3！）\n";
    int casted{static_cast<int>(d)};      // 想显式截断？用 static_cast 把"意图"写出来
    std::cout << "int casted{static_cast<int>(d)} = " << casted
              << "（{} + 显式转换：既合法又安全）\n";

    // 经典陷阱：vector 的 {} 是"元素列表"，不是"数量"！
    std::vector<int> v1{5};               // 1 个元素：值 5
    std::vector<int> v2(5);               // 5 个元素：全 0（圆括号才是"数量"）
    std::cout << "vector<int> v1{5} → 元素个数 " << v1.size() << "，元素值 " << v1[0] << '\n';
    std::cout << "vector<int> v2(5) → 元素个数 " << v2.size()
              << "（{} 与 () 含义不同，这是面试高频陷阱）\n";

    std::cout << "\n========== 3. nullptr：类型安全的空指针 ==========\n";
    int* p = nullptr;                     // C++11 起的标准空指针写法
    std::cout << "int* p = nullptr; p == nullptr ? " << (p == nullptr) << '\n';

    // NULL 的本质：在 g++ 里是 __null（可当作整数 0 用）→ 类型不安全
    // 注意：这一行会触发 -Wconversion-null 警告（"converting to non-pointer type 'int'
    // from NULL"）—— 本警告【故意保留】：它本身就是教学证据——编译器亲口告诉你
    // "NULL 被当成非指针类型用"，证明 NULL 不是类型安全的空指针。编译输出见文件尾。
    int zero2 = NULL;                     // 居然能编译！NULL 被当成整数塞进 int（带警告）
    std::cout << "int zero2 = NULL; → zero2 = " << zero2
              << "（NULL 能当整数用，暴露了它本质是 0；编译器为此发出警告）\n";
    // 重载场景：NULL 在"整数版本"与"指针版本"之间摇摆，甚至编译歧义
    std::cout << "which(nullptr) → ";
    which(nullptr);                       // 编译期精准匹配 void* 版本
    // which(NULL);   // 编译错误（歧义）！__null 同时能转 int 和 void*，两个重载都匹配：
    //                 // error: call of overloaded 'which(NULL)' is ambiguous
    std::cout << "which(NULL) 会歧义 —— 这就是 nullptr 存在的意义："
                 "空指针就是空指针，别跟整数混为一谈\n";

    std::cout << "\n========== 4. 结构化绑定：一次解包 ==========\n";
    std::pair<int, std::string> kv{7, "seven"};
    auto [num, word] = kv;                // C++17：把 pair 的两个成员解包到 num 和 word
    std::cout << "pair 解包 → num = " << num << "，word = " << word << '\n';

    int arr3[3]{10, 20, 30};
    auto [x1, x2, x3] = arr3;             // 数组也能按顺序解包
    std::cout << "数组解包 → " << x1 << "、" << x2 << "、" << x3 << '\n';

    // 真实场景：遍历 map 时不再写 it->first / it->second
    std::cout << "遍历 map（结构化绑定 + 范围 for + const auto& 三件套）：\n";
    for (const auto& [key, score] : scores) {
        std::cout << "    " << key << " 的分数 = " << score << '\n';
    }

    std::cout << "\n========== 5. 范围 for + auto：告别迭代器噪声 ==========\n";
    std::vector<std::string> langs{"C++11", "C++14", "C++17", "C++20"};
    for (const auto& lang : langs) {      // const auto&：只读 + 零拷贝（不复制整个字符串）
        std::cout << "    " << lang << '\n';
    }
    for (auto& lang : langs) {            // auto&：引用，改的是容器本体
        lang += " ✅";
    }
    std::cout << "用 auto& 修改后：";
    for (const auto& lang : langs) std::cout << lang << ' ';
    std::cout << '\n';
    // 取值经验：只要不修改就用 const auto&（零拷贝、防误改）；
    // 要修改就用 auto&；要"副本"才用 auto（默认拷贝，字符串会深拷贝，慎用）。

    std::cout << "\n========== 6. using 类型别名：typedef 的现代替代 ==========\n";
    using IntVec = std::vector<int>;      // C++11 using 别名：类型名写在左边，可读性好
    typedef std::vector<int> OldIntVec;   // C 语言 typedef：类型名混在声明中间
    IntVec iv{1, 2, 3};
    OldIntVec ov{4, 5, 6};
    std::cout << "using 别名 vector 大小 = " << iv.size()
              << "；typedef 版本 = " << ov.size() << '\n';
    Vec<double> dv{1.5, 2.5, 3.5};        // 别名模板（见文件头）：typedef 做不到
    std::cout << "别名模板 Vec<double> 元素数 = " << dv.size()
              << "，首元素 = " << dv[0] << "（typedef 无法定义模板别名）\n";

    std::cout << "\n程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 01_auto与初始化.cpp -o /tmp/a01
   编译输出（唯一警告，故意保留，见代码第 104-108 行注释）：
   01_auto与初始化.cpp:108:17: warning: converting to non-pointer type 'int' from NULL [-Wconversion-null]

   运行输出（本机实测：g++ 15.2 / Ubuntu 26.04 / x86-64）：
   ========== 1. auto：让编译器替你写类型 ==========
   auto x = 42 → 42（typeid 显示底层类型为 i）
   const int ci = 100; auto a = ci;
       a 是 const 吗？false（const 被丢弃！）
   auto& ra = ci;
       ra 是引用吗？true；去掉引用后是 const 吗？true
   const auto& cra = ci;  → 是 const 引用：true
   auto it = scores.begin() → 首元素是 {Alice, 95}；it0 == it1 吗？true（两者是同一个类型，auto 只是替你省了打字）

   ========== 2. 列表初始化 {}：拒绝窄化转换 ==========
   int n{42} = 42；int zero{} = 0（{} 自动零初始化，不会残留垃圾值）
   int legacy = d; → 3（老式 = 允许窄化，3.14159 被静默截断成 3！）
   int casted{static_cast<int>(d)} = 3（{} + 显式转换：既合法又安全）
   vector<int> v1{5} → 元素个数 1，元素值 5
   vector<int> v2(5) → 元素个数 5（{} 与 () 含义不同，这是面试高频陷阱）

   ========== 3. nullptr：类型安全的空指针 ==========
   int* p = nullptr; p == nullptr ? true
   int zero2 = NULL; → zero2 = 0（NULL 能当整数用，暴露了它本质是 0；编译器为此发出警告）
   which(nullptr) →     被调用的是 which(void*) —— 指针版本
   which(NULL) 会歧义 —— 这就是 nullptr 存在的意义：空指针就是空指针，别跟整数混为一谈

   ========== 4. 结构化绑定：一次解包 ==========
   pair 解包 → num = 7，word = seven
   数组解包 → 10、20、30
   遍历 map（结构化绑定 + 范围 for + const auto& 三件套）：
       Alice 的分数 = 95
       Bob 的分数 = 87
       Cara 的分数 = 91

   ========== 5. 范围 for + auto：告别迭代器噪声 ==========
       C++11
       C++14
       C++17
       C++20
   用 auto& 修改后：C++11 ✅ C++14 ✅ C++17 ✅ C++20 ✅ 

   ========== 6. using 类型别名：typedef 的现代替代 ==========
   using 别名 vector 大小 = 3；typedef 版本 = 3
   别名模板 Vec<double> 元素数 = 3，首元素 = 1.5（typedef 无法定义模板别名）

   程序正常结束。

   逐行解析（结合知识点）：
   - "auto x = 42 → 42（typeid 显示底层类型为 i）"：typeid(...).name() 返回编译器内部
     类型名，'i' 就是 int —— 证明 auto 推导出的就是 int，与手写 int 完全等价。
   - "a 是 const 吗？false"：auto a = ci 把 const int 推导成 int，顶层 const 被丢弃。
     这是推导规则第一条：auto 默认按"值"拷贝，拷贝品不需要 const。
   - "ra 是引用吗？true；去掉引用后是 const 吗？true"：auto& 显式要引用，此时 const
     得以保留（ra 是 const int&）—— 这就是"auto 丢 const，auto& 不丢"的实证。
   - "const auto& cra = ci → 是 const 引用：true"：最保险写法：无论右侧是不是 const，
     都得到一个只读引用，且零拷贝 —— 遍历大容器时的默认选择。
   - "it0 == it1 吗？true"：手写 40+ 字符类型名与 auto 得到完全相同的迭代器对象，
     印证 ES.11 建议"几乎不用写类型名"。
   - "int legacy = d; → 3"：老式 = 初始化把 3.14159 静默截断为 3，无任何提示 —— 这正是
     窄化转换的隐患；而 int bad{d} 在编译期就被拒绝（见代码注释中的真实报错）。
   - "vector<int> v1{5} → 元素个数 1，元素值 5；v2(5) → 元素个数 5"：{} 是"元素列表"，
     () 是"数量"，两者语义不同 —— 面试高频陷阱，务必牢记。
   - "int zero2 = NULL; → zero2 = 0"：NULL 能被塞进 int，且编译器发出 -Wconversion-null
     警告 —— NULL 本质是 0 的直接证据。
   - "which(nullptr) → 被调用的是 which(void*) —— 指针版本"：nullptr 类型是 nullptr_t，
     只能转指针，重载决议时精准命中指针版本。
   - "pair 解包 → num = 7，word = seven；数组解包 → 10、20、30"：结构化绑定把复合值
     一次性拆开，免去 .first/.second 或下标访问。
   - "遍历 map"三行输出：结构化绑定 + 范围 for + const auto& 组合，遍历关联容器时
     再也不用写 it->first / it->second，这是 C++17 后最常用的遍历写法。
   - "用 auto& 修改后：C++11 ✅ ..."：auto& 是引用，lang += " ✅" 直接改容器元素本体；
     若写成 auto（值拷贝）则改的是副本，容器纹丝不动 —— 这是范围 for 最常见的坑。
   - "别名模板 Vec<double> 元素数 = 3"：using 支持模板别名，typedef 做不到 —— 例程
     01 六个知识点全部实测验证完毕。
   - 编译警告说明：唯一的 -Wconversion-null 警告是故意保留的教学证据（代码注释已说明），
     它证明"NULL 被当非指针类型用"这个不安全事实；正式工程代码里绝不会有这行。 */
