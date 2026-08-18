/*
 * ============================================================
 * 01_运算符重载基础.cpp —— 让自定义类型像 int 一样用 + - == <<
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 11 章《使用类》—— 运算符重载
 * 学习目标：
 *   1. 掌握 operator 关键字与重载语法（operator+、operator== 等）
 *   2. 理解重载规则：不可重载 :: . .* ?: sizeof；不能发明新运算符；
 *      至少一个操作数必须是类类型；优先级/结合性/操作数个数不可改变
 *   3. 区分"成员函数版本"与"非成员函数版本"：谁在左边决定走哪条路
 *   4. 掌握 ++ 前置/后置重载的区别（后置带 int 哑参数）
 *   5. 对照行业范例：std::string 的 +、std::vector 的 [] 就是运算符重载
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 01_运算符重载基础.cpp -o /tmp/ov11_01
 *   /tmp/ov11_01
 * ============================================================
 */
#include <iostream>
#include <string>
#include <vector>

// ---------- 自定义类 Time：2 小时 35 分 这种"小时:分钟"表示 ----------
// 为什么用类而不是两个 int？因为"时间相加"涉及 60 进制进位（35 分 + 40 分 = 1 小时 15 分），
// 写成类可以把进位规则封装起来，调用方永远不用担心 60 进制 —— 这正是运算符重载的动机。
class Time {
private:
    int hours_;      // 小时部分（永远 >= 0）
    int minutes_;    // 分钟部分（永远 0..59，由构造函数保证）

public:
    // 构造函数：把"任意分钟数"归一化成"小时:分钟"（60 进制进位在这里一次完成）
    Time(int h = 0, int m = 0) {
        int total = h * 60 + m;        // 统一换算成分钟，归一化只写一遍
        hours_ = total / 60;           // C++17 整除向 0 截断
        minutes_ = total % 60;
        if (minutes_ < 0) {            // 负数分钟修正（如 0:-5 → -1:55）
            minutes_ += 60;
            --hours_;
        }
    }

    // 私有辅助：换算成总分钟数，供各运算符复用（私有方法，只有成员和友元能调）
    int toMinutes() const { return hours_ * 60 + minutes_; }

    // ---- 成员函数版本 operator+：Time + Time ----
    // 写法上的本质：a + b 被编译器翻译成 a.operator+(b)，
    // 即"左操作数 a 是调用者（this），右操作数 b 是形参"。
    Time operator+(const Time& rhs) const {
        return Time(0, toMinutes() + rhs.toMinutes());   // 构造时自动进位
    }

    // ---- 成员函数版本 operator+ 的另一个重载：Time + int（加分钟数）----
    // 操作数个数不变（仍是二元），只是形参类型不同 —— 重载靠参数区分
    Time operator+(int minutes) const {
        return Time(0, toMinutes() + minutes);
    }

    // ---- 非成员版本（友元）operator+：int + Time ----
    // 当 int 在左边时（45 + t1），左边不是 Time 对象、没有成员函数可调用，
    // 编译器只能找"非成员函数" operator+(int, Time)。
    // 它要访问私有成员 toMinutes()，所以必须声明为 friend（friend 原理见 02 例程）。
    friend Time operator+(int minutes, const Time& t);

    // ---- 成员函数版本 operator-：Time - Time ----
    Time operator-(const Time& rhs) const {
        return Time(0, toMinutes() - rhs.toMinutes());   // 差值交给构造函数归一化
    }

    // ---- 成员函数版本 operator==：判等 ----
    // 行业惯例：== 用"值语义"比较（这里按总分钟数比，1:30 与 1:30 相等）
    bool operator==(const Time& rhs) const {
        return toMinutes() == rhs.toMinutes();
    }

    // ---- 前置 ++：++t ----
    // 前置语义"先自增再取值"：返回自身引用（引用才能支持 ++(++t) 链式）
    Time& operator++() {
        ++minutes_;                              // 分钟 +1
        if (minutes_ == 60) { minutes_ = 0; ++hours_; }   // 满 60 分钟进位
        return *this;                            // 返回自增后的自己（引用）
    }

    // ---- 后置 ++：t++ ----
    // 后置语义"先取值再自增"：必须返回自增前的旧值（副本）。
    // 语法区分全靠那个 int 哑参数：它只是"我是后置"的标记，没有实际值，
    // 所以故意不写名字 —— 写名字反而会触发 -Wunused-parameter 警告。
    Time operator++(int) {
        Time old = *this;                        // 先保存旧值副本
        ++(*this);                               // 复用前置自增逻辑（内部 *this 就是 ++t）
        return old;                              // 返回旧值（临时对象，按值返回）
    }

    // ---- 友元 operator<<：std::cout << t ----
    // 输出运算符必须是非成员：std::cout << t 等价于 operator<<(std::cout, t)，
    // cout 在左边。若写成成员 t.operator<<(cout)，调用就变成 t << cout，方向反了。
    // 要读私有字段 hours_/minutes_ → friend（完整原理见 02 例程）。
    friend std::ostream& operator<<(std::ostream& os, const Time& t);
};

// 非成员 operator+ 的定义：int 在左边时复用成员版，一行搞定
// （注意：类外定义时不需要 friend 关键字，也不需要 Time:: 前缀——它不是成员）
Time operator+(int minutes, const Time& t) {
    return t + minutes;                          // t + minutes 走的是成员版 operator+(int)
}

// 友元 operator<< 的定义：返回流引用，支持 cout << a << b 链式输出
std::ostream& operator<<(std::ostream& os, const Time& t) {
    os << t.hours_ << ':' << (t.minutes_ < 10 ? "0" : "") << t.minutes_;
    return os;
}

int main() {
    // ---------- 1. 基础四则：+ - == ----------
    Time t1(2, 35);              // 2 小时 35 分 = 155 分钟
    Time t2(1, 40);              // 1 小时 40 分 = 100 分钟
    std::cout << "t1 = " << t1 << '\n';          // 用重载的 << 输出（友元）
    std::cout << "t2 = " << t2 << '\n';

    Time sum = t1 + t2;          // t1 + t2 被翻译成 t1.operator+(t2)：t1 是调用者
    std::cout << "t1 + t2 = " << sum << '\n';    // 155+100=255 分 → 4:15

    // 显式写出成员调用，证明"a + b 就是 a.operator+(b)"这一机制本身
    Time sum2 = t1.operator+(t2);
    std::cout << "t1.operator+(t2) = " << sum2 << '\n';   // 与 t1 + t2 完全相同

    Time diff = t1 - t2;         // 155-100=55 分 → 0:55
    std::cout << "t1 - t2 = " << diff << '\n';

    // 重载 == 后就能直接比较对象（行业惯例：自定义类型都应支持 ==）
    std::cout << "t1 == t2 ? " << (t1 == t2) << '\n';              // 0（假）
    std::cout << "t1 == Time(2,35) ? " << (t1 == Time(2, 35)) << '\n';  // 1（真）

    // ---------- 2. 成员 vs 非成员：谁在左边 ----------
    Time plus90 = t1 + 90;       // int 在右边 → 成员版 t1.operator+(90)，155+90=245 分 → 4:05
    std::cout << "t1 + 90(分钟) = " << plus90 << '\n';

    Time plus45 = 45 + t1;       // int 在左边 → 45 没有成员函数 → 非成员版 operator+(45, t1)
    std::cout << "45(分钟) + t1 = " << plus45 << '\n';   // 45+155=200 分 → 3:20

    // ---------- 3. 优先级与结合性不可改变 ----------
    // operator+ 永远是二元、左结合的：t1 + t2 + Time(0,55) 等价于 (t1+t2)+Time(0,55)
    // 255+55=310 分 → 5:10。编译器不会因为"看起来像数学"就改变这些规则。
    Time chained = t1 + t2 + Time(0, 55);
    std::cout << "t1 + t2 + Time(0,55) = " << chained << '\n';

    // ---------- 4. 前置 ++ 与后置 ++ 的区别 ----------
    Time t4(1, 59);              // 1 小时 59 分：自增一次正好演示 60 进制进位
    Time& r = ++t4;              // 前置：返回引用。t4 变 2:00，r 就是 t4 本身
    std::cout << "++t4 = " << t4 << "（&r == &t4 ? " << (&r == &t4) << "，引用同一对象）\n";

    Time old = t4++;             // 后置：返回旧值副本 2:00，t4 再自增变 2:01
    std::cout << "t4++ 返回的旧值 = " << old << "，之后 t4 = " << t4 << '\n';

    // ---------- 5. 行业范例：标准库就是运算符重载大户 ----------
    // std::string 的 +：字符串拼接。注意 s1 + " " 里字面量在右边走成员版，
    // 而 "Hello" + s2 这种字面量在左边的写法也能编译 —— 因为标准库提供了
    // 非成员重载 operator+(const char*, const std::string&)（libstdc++ 头文件可见）。
    // 时间复杂度 O(n+m)：结果字符串要新分配 n+m 字节。
    std::string s1 = "Hello", s2 = "World";
    std::string s3 = s1 + " " + s2;
    std::cout << "s1 + \" \" + s2 = " << s3 << '\n';

    // std::vector 的 []：operator[] 重载。O(1) 常数时间、不做越界检查
    // （越界是未定义行为；要检查就用 v.at(i)，越界抛 std::out_of_range 异常）。
    // 这也是运算符重载"让容器用起来像数组"的经典案例。
    std::vector<int> v{10, 20, 30};
    v[1] = 99;                   // 等价于 v.operator[](1) = 99
    std::cout << "v[1] = " << v[1] << "，v.size() = " << v.size() << '\n';

    // ---------- 6. 重载规则备忘（以下全部是编译错误，取消注释即可验证）----------
    // ① 不可重载的运算符：::（作用域解析）、.（成员访问）、.*（成员指针解引用）、
    //    ?:（三目条件）、sizeof。另有 typeid、alignof、noexcept、decltype 以及
    //    四个类型转换运算符（static_cast 等）也不可重载。
    // ② 不能发明新运算符：t1 ** t2;            // 错误：** 不是 C++ 运算符
    // ③ 至少一个操作数必须是类类型：
    //    int operator+(int a, int b);          // 错误：不能重载 int+int
    // ④ 操作数个数不可变：operator+ 永远是二元，operator++ 永远是一元。
    // ⑤ 优先级与结合性不可变（上面第 3 节已演示）。
    // ⑥ 成员版与非成员版同时提供同一签名会二义性：
    //    Time operator+(const Time&, const Time&);  // 若再写这个，t1+t2 会报 ambiguous

    std::cout << "程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 01_运算符重载基础.cpp -o /tmp/ov11_01
   编译结果：零警告通过（g++ 15.2 / Ubuntu 26.04 / x86-64）
   运行输出（本机实测，重定向自真实执行）：
   t1 = 2:35
   t2 = 1:40
   t1 + t2 = 4:15
   t1.operator+(t2) = 4:15
   t1 - t2 = 0:55
   t1 == t2 ? 0
   t1 == Time(2,35) ? 1
   t1 + 90(分钟) = 4:05
   45(分钟) + t1 = 3:20
   t1 + t2 + Time(0,55) = 5:10
   ++t4 = 2:00（&r == &t4 ? 1，引用同一对象）
   t4++ 返回的旧值 = 2:00，之后 t4 = 2:01
   s1 + " " + s2 = Hello World
   v[1] = 99，v.size() = 3
   程序正常结束。

   逐行解析（结合知识点）：
   - "t1 = 2:35 / t2 = 1:40"：<< 是友元非成员函数 operator<<(cout, t)，输出私有字段。
     若把 << 写成成员，就得 t << cout 才能调用 —— 方向反了，这就是"cout 在左边
     必须用非成员"的直观证据（02 例程详解）。
   - "t1 + t2 = 4:15"：155 分 + 100 分 = 255 分，构造函数归一化成 4 小时 15 分 ——
     60 进制进位被封装进类，调用方写 t1 + t2 就像写两个 int 相加。
   - "t1.operator+(t2) = 4:15"：与上一行完全一致，证明 a + b 编译期就是 a.operator+(b)，
     成员版本的本质是"左操作数是 this"。
   - "t1 - t2 = 0:55"：155-100=55 分 → 0:55。减法复用构造函数的归一化。
   - "t1 == t2 ? 0 / t1 == Time(2,35) ? 1"：operator== 按总分钟数比较（值语义），
     2:35 与 2:35 相等，与 1:40 不等。
   - "t1 + 90(分钟) = 4:05"：int 在右边，走成员版 operator+(int)：155+90=245 分 → 4:05。
   - "45(分钟) + t1 = 3:20"：int 在左边，45 没有成员函数 → 编译器找到非成员版
     operator+(45, t1)：45+155=200 分 → 3:20。这就是"谁在左边决定调用方式"，
     std::string 的 "abc" + s 能编译也是同一机制。
   - "t1 + t2 + Time(0,55) = 5:10"：255+55=310 分 → 5:10。+ 保持左结合、优先级不变，
     重载无法改变这些语言规则。
   - "++t4 = 2:00（&r == &t4 ? 1）"：1:59 前置自增进位成 2:00；r 是返回的引用，
     地址与 t4 相同，证明前置返回"自增后的同一个对象"。
   - "t4++ 返回的旧值 = 2:00，之后 t4 = 2:01"：后置先拷贝旧值 2:00 再自增，
     t4 变成 2:01 —— 前置/后置语义差别被 int 哑参数区分，实测分毫不差。
   - "s1 + \" \" + s2 = Hello World"：std::string 的 operator+ 是标准库重载，
     O(n+m) 拼接，字面量左右两边都能用（非成员重载保证）。
   - "v[1] = 99，v.size() = 3"：vector 的 operator[] 重载让下标赋值像数组一样自然，
     O(1) 且不查越界（行业事实：越界访问是未定义行为，调试可用 -fsanitize=address 抓）。 */
