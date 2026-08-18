/*
 * ============================================================
 * 03_lambda与算法.cpp —— 匿名函数与 STL 算法：lambda 实战
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 18 章《探讨 C++ 新标准》—— lambda
 *              （前置：第 7/8 章函数指针、第 16 章 STL 的 sort/find_if/for_each）
 * 学习目标：
 *   1. lambda 语法：[捕获](参数) -> 返回类型 { 函数体 }；返回类型可省略（自动推导）
 *   2. 捕获方式：= 值捕获、& 引用捕获、[this]、初始化捕获、mutable
 *   3. 泛型 lambda：参数用 auto，一个 lambda 通吃多种类型
 *   4. lambda 做谓词：sort / for_each / find_if / count_if 真实场景
 *      （按年龄排序员工、按价格筛选商品）
 *   5. std::function 与 lambda 互转；与函数指针的对比
 *      （捕获了状态的 lambda 不能转函数指针）
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 03_lambda与算法.cpp -o /tmp/a03
 *   /tmp/a03
 * ============================================================
 */
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>   // sort / find_if / for_each / count_if
#include <functional>  // std::function
#include <map>
#include <utility>     // std::move

// 员工结构体：真实场景的数据（名字、年龄、工资）
struct Employee {
    std::string name;
    int age;
    double salary;
};

// 商品结构体：真实场景的数据（名字、价格）
struct Product {
    std::string name;
    double price;
};

// 普通函数：作为"函数指针 / std::function"的对照物（第 7 章知识）
int add(int a, int b) { return a + b; }

int main() {
    std::cout << "========== 1. lambda 基本语法 ==========\n";
    // 完整语法：[捕获列表](参数列表) -> 返回类型 { 函数体 }
    // 返回类型可以省略：编译器从 return 语句自动推导
    auto square = [](int x) { return x * x; };        // 推导返回类型为 int
    std::cout << "[](int x){ return x*x; }(7) = " << square(7) << '\n';
    // 显式返回类型：可读性更好，也是"函数体里有多条 return"时的必需写法
    auto add3 = [](int a, int b) -> int { return a + b; };
    std::cout << "[](int a,int b)->int { return a+b; }(2,3) = " << add3(2, 3) << '\n';
    // 没有参数和捕获时，捕获列表和参数表都可以空着
    auto hello = [] { return std::string("lambda 无参无捕获"); };
    std::cout << "[] { ... }() = " << hello() << '\n';
    // lambda 本质是编译器生成的匿名类对象，用 () 调用（函数调用运算符重载）

    std::cout << "\n========== 2. 捕获方式：值 / 引用 / mutable / 初始化捕获 ==========\n";
    int base = 10;
    auto byValue = [base](int x) { return base + x; };   // [base]：值捕获，把 base 拷贝进 lambda
    std::cout << "值捕获 [base](5) = " << byValue(5)
              << "，外部 base 仍为 " << base << '\n';
    auto byRef = [&base](int x) { base += x; return base; };  // [&base]：引用捕获，可修改外部变量
    std::cout << "引用捕获 [&base](5) 后 base = " << byRef(5) << '\n';

    // mutable：值捕获的副本默认 const，加 mutable 后 lambda 内可修改这份副本（不影响外部）
    int n = 1;
    auto counter = [n]() mutable { return ++n; };       // 每次调用 ++ 的是内部副本
    std::cout << "mutable 值捕获计数：" << counter() << "、" << counter()
              << "；外部 n 仍为 " << n << '\n';

    // 初始化捕获（C++14）：把外部对象"移进"lambda，避免拷贝大对象
    std::string owner = "Alice";
    auto greet = [msg = std::move(owner)] {             // owner 被移动进 lambda
        return "Hello, " + msg;
    };
    std::cout << "初始化捕获：" << greet() << '\n';
    std::cout << "（owner 已被移走，长度为 " << owner.size() << " —— 零拷贝！）\n";

    // [this] 捕获：在成员函数里写 lambda 时，捕获 this 以访问成员变量
    struct Accumulator {
        int total = 0;
        void addAll(const std::vector<int>& xs) {
            std::for_each(xs.begin(), xs.end(),
                          [this](int v) { total += v; });  // [this]：lambda 内可读写 total
        }
    };
    Accumulator acc;
    acc.addAll({1, 2, 3, 4, 5});
    std::cout << "[this] 捕获：累加 1..5 = " << acc.total << '\n';

    std::cout << "\n========== 3. 泛型 lambda：参数用 auto ==========\n";
    // C++14 起 lambda 参数可以写 auto —— 一个 lambda 变成函数模板
    auto addAny = [](auto a, auto b) { return a + b; };
    std::cout << "addAny(3, 4) = " << addAny(3, 4)
              << "；addAny(1.5, 2.5) = " << addAny(1.5, 2.5)
              << "；addAny(\"C++\", \"17\") = "
              << addAny(std::string("C++"), std::string("17")) << '\n';

    std::cout << "\n========== 4. lambda 做谓词：真实业务场景 ==========\n";
    std::vector<Employee> staff{
        {"张三", 34, 12000.0},
        {"李四", 29, 9500.0},
        {"王五", 41, 18000.0},
        {"赵六", 25, 8000.0},
    };
    // 场景 A：按年龄升序排序 —— 比较逻辑直接内联在调用处，不用写独立比较函数
    std::sort(staff.begin(), staff.end(),
              [](const Employee& a, const Employee& b) { return a.age < b.age; });
    std::cout << "按年龄升序：\n";
    for (const auto& e : staff) {
        std::cout << "    " << e.name << " 年龄 " << e.age << " 工资 " << e.salary << '\n';
    }
    // 场景 B：按工资降序 —— 换个 lambda 就换种排序规则
    std::sort(staff.begin(), staff.end(),
              [](const Employee& a, const Employee& b) { return a.salary > b.salary; });
    std::cout << "按工资降序第一名：" << staff.front().name
              << "（工资 " << staff.front().salary << "）\n";

    // 场景 C：find_if 找第一个年龄 >= 30 的员工（返回迭代器）
    auto it = std::find_if(staff.begin(), staff.end(),
                           [](const Employee& e) { return e.age >= 30; });
    if (it != staff.end()) {
        std::cout << "find_if 找到第一个年龄≥30 的员工：" << it->name << '\n';
    }
    // 场景 D：count_if 统计工资 > 10000 的人数
    auto rich = std::count_if(staff.begin(), staff.end(),
                              [](const Employee& e) { return e.salary > 10000; });
    std::cout << "工资 > 10000 的员工有 " << rich << " 人\n";

    // 场景 E：按价格筛选商品 —— 阈值来自外部变量，用值捕获 [budget]
    std::vector<Product> shop{{"键盘", 299.0}, {"鼠标", 89.0}, {"显示器", 1299.0}, {"U盘", 59.0}};
    double budget = 200.0;
    std::cout << "预算 " << budget << " 元内的商品：\n";
    std::for_each(shop.begin(), shop.end(), [budget](const Product& p) {
        if (p.price <= budget) {
            std::cout << "    " << p.name << " " << p.price << " 元\n";
        }
    });

    std::cout << "\n========== 5. std::function：可调用对象的\"容器\" ==========\n";
    // 普通函数 → std::function
    std::function<int(int, int)> f1 = add;
    std::cout << "std::function 装普通函数 add(3,4) = " << f1(3, 4) << '\n';
    // 无捕获 lambda → std::function
    std::function<int(int, int)> f2 = [](int a, int b) { return a * b; };
    std::cout << "std::function 装 lambda(3,4) = " << f2(3, 4) << '\n';
    // 有捕获 lambda → std::function（捕获的状态被 std::function 内部保存）
    int factor = 10;
    std::function<int(int)> f3 = [factor](int x) { return x * factor; };
    std::cout << "std::function 装有捕获的 lambda(7) = " << f3(7) << '\n';
    // 真实场景：操作分发表（命令模式/按键绑定/插件注册表都是这个套路）
    std::map<char, std::function<int(int, int)>> ops;
    ops['+'] = [](int a, int b) { return a + b; };
    ops['-'] = [](int a, int b) { return a - b; };
    ops['*'] = [](int a, int b) { return a * b; };
    std::cout << "操作分发表：6 + 2 = " << ops['+'](6, 2)
              << "，6 - 2 = " << ops['-'](6, 2)
              << "，6 * 2 = " << ops['*'](6, 2) << '\n';

    std::cout << "\n========== 6. 与函数指针的对比 ==========\n";
    // 普通函数 → 函数指针（第 7 章：函数也有地址）
    int (*fp)(int, int) = add;
    std::cout << "函数指针 fp = add；fp(5, 6) = " << fp(5, 6) << '\n';
    // 无捕获 lambda 可以转换成函数指针（编译器生成一个普通函数）
    int (*fp2)(int, int) = [](int a, int b) { return a + b; };
    std::cout << "无捕获 lambda 可转函数指针 fp2(5, 6) = " << fp2(5, 6) << '\n';
    // 有捕获的 lambda 不能转函数指针：
    // int (*fp3)(int) = [factor](int x) { return x * factor; };   // 编译错误！
    // g++ 15.2 实测：error: cannot convert 'main()::<lambda(int)>' to 'int (*)(int)'
    // 原因：捕获的 factor 存在 lambda 对象里（成员变量），而函数指针只有一个地址，
    // 装不下这份状态。需要"带状态的函数"时用 std::function。
    std::cout << "有捕获的 lambda 无法转函数指针（状态无处安放）—— "
                 "要传递\"带状态的函数\"必须用 std::function\n";

    std::cout << "\n程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 03_lambda与算法.cpp -o /tmp/a03
   编译状态：零警告通过。
   运行输出（本机实测：g++ 15.2 / Ubuntu 26.04 / x86-64）：
   ========== 1. lambda 基本语法 ==========
   [](int x){ return x*x; }(7) = 49
   [](int a,int b)->int { return a+b; }(2,3) = 5
   [] { ... }() = lambda 无参无捕获

   ========== 2. 捕获方式：值 / 引用 / mutable / 初始化捕获 ==========
   值捕获 [base](5) = 15，外部 base 仍为 10
   引用捕获 [&base](5) 后 base = 15
   mutable 值捕获计数：2、3；外部 n 仍为 1
   初始化捕获：Hello, Alice
   （owner 已被移走，长度为 0 —— 零拷贝！）
   [this] 捕获：累加 1..5 = 15

   ========== 3. 泛型 lambda：参数用 auto ==========
   addAny(3, 4) = 7；addAny(1.5, 2.5) = 4；addAny("C++", "17") = C++17

   ========== 4. lambda 做谓词：真实业务场景 ==========
   按年龄升序：
       赵六 年龄 25 工资 8000
       李四 年龄 29 工资 9500
       张三 年龄 34 工资 12000
       王五 年龄 41 工资 18000
   按工资降序第一名：王五（工资 18000）
   find_if 找到第一个年龄≥30 的员工：王五
   工资 > 10000 的员工有 2 人
   预算 200 元内的商品：
       鼠标 89 元
       U盘 59 元

   ========== 5. std::function：可调用对象的"容器" ==========
   std::function 装普通函数 add(3,4) = 7
   std::function 装 lambda(3,4) = 12
   std::function 装有捕获的 lambda(7) = 70
   操作分发表：6 + 2 = 8，6 - 2 = 4，6 * 2 = 12

   ========== 6. 与函数指针的对比 ==========
   函数指针 fp = add；fp(5, 6) = 11
   无捕获 lambda 可转函数指针 fp2(5, 6) = 11
   有捕获的 lambda 无法转函数指针（状态无处安放）—— 要传递"带状态的函数"必须用 std::function

   程序正常结束。

   逐行解析（结合知识点）：
   - "[](int x){ return x*x; }(7) = 49"：lambda 就地定义就地调用；(7) 就是调用它的参数。
     返回类型被自动推导为 int（函数体只有一条 return x*x）。
   - "值捕获 [base](5) = 15，外部 base 仍为 10"：值捕获是"拍快照"——lambda 里改的是
     自己的副本，外部变量纹丝不动（15 = 10+5，而 base 还是 10）。
   - "引用捕获 [&base](5) 后 base = 15"：引用捕获"牵线"——lambda 内 base += 5 直接改
     外部变量本体（10→15）。用 & 捕获能省拷贝，但 lambda 存活期超过变量就会悬挂，
     务必小心。
   - "mutable 值捕获计数：2、3；外部 n 仍为 1"：mutable 让值捕获的副本可修改，
     每次调用 ++ 的是内部副本（1→2→3），外部 n 始终是 1。
   - "初始化捕获：Hello, Alice；（owner 已被移走，长度为 0）"：C++14 的 [msg =
     std::move(owner)] 把 owner 的字符串缓冲区"搬"进 lambda，零拷贝；
     owner 变成空串 —— 与例程 04 的移动语义呼应。
   - "[this] 捕获：累加 1..5 = 15"：成员函数里的 lambda 用 [this] 才能访问 total；
     现代 C++ 中 for_each + [this] 是"循环里改成员"的惯用写法。
   - "addAny(3,4)=7 / addAny(1.5,2.5)=4 / addAny("C++","17")=C++17"：泛型 lambda 参数
     auto 让同一份代码实例化成 int、double、string 三个版本 —— 函数模板的语法糖。
   - 排序输出："按年龄升序：赵六25→李四29→张三34→王五41" —— sort 的第三个参数就是
     谓词，lambda 内联比较逻辑，不用再写命名比较函数（第 16 章 STL 的现代用法）。
   - "按工资降序第一名：王五"：换个 lambda 就换种排序规则 —— lambda 让"策略"即写即用。
   - "find_if 找到第一个年龄≥30 的员工：王五"：注意此时容器是按工资降序排的
     （王五41、张三34、李四29、赵六25），所以第一个满足 age>=30 的是王五 ——
     印证 find_if 是"线性查找第一个满足谓词的元素"，与排序状态强相关。
   - "工资 > 10000 的员工有 2 人"：count_if 用谓词统计 —— 张三 12000 与王五 18000。
   - "预算 200 元内的商品：鼠标 89 元、U盘 59 元"：for_each + 值捕获 [budget] 做筛选打印，
     阈值从外部变量进来 —— 这正是"带状态的函数"的雏形。
   - "std::function 装普通函数 add(3,4) = 7 / 装 lambda(3,4) = 12 / 装有捕获的 lambda(7) = 70"：
     std::function 是"可调用对象的通用容器"：函数指针、无捕获 lambda、有捕获 lambda
     全能装，捕获的状态由 std::function 内部保管（可能堆分配）。
   - "操作分发表：6 + 2 = 8，6 - 2 = 4，6 * 2 = 12"：map<char, std::function<...>> 存
     lambda —— 命令模式/按键绑定/插件注册表全是这个套路，真实工程里随处可见。
   - "函数指针 fp = add；fp(5, 6) = 11" 与 "无捕获 lambda 可转函数指针 fp2(5, 6) = 11"：
     无捕获 lambda 没有状态，等价于普通函数，能退化成函数指针（编译器自动生成）。
   - 最后一行结论：有捕获的 lambda 携带成员数据，函数指针只有一个地址装不下，
     编译报错 cannot convert 'main()::<lambda(int)>' to 'int (*)(int)'（见代码注释），
     必须用 std::function —— 这就是"函数指针 → lambda → std::function"的演化主线。 */