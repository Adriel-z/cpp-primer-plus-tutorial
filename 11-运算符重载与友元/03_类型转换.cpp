/*
 * ============================================================
 * 03_类型转换.cpp —— 转换构造函数、explicit 与转换运算符
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 11 章《使用类》—— 类转换
 * 学习目标：
 *   1. 掌握转换构造函数（一个参数的构造函数 = 隐式转换的入口）
 *   2. 掌握 explicit：把"危险"的隐式转换关掉（构造函数 C++98 起支持，
 *      转换运算符 C++11 起支持）
 *   3. 掌握转换运算符 operator double() 等的写法与风险
 *   4. 理解"C++ 默认隐式转换是历史包袱"：从 C 继承而来，事故案例
 *      是 1999 年 NASA 火星气候探测者号因单位换算错误坠毁（损失约 1.25 亿美元）
 *   5. 认识隐式转换的歧义与意外：std::vector<bool> 代理对象问题、
 *      chrono 的"无损才隐式"设计、标准库自己的 explicit 用法
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 03_类型转换.cpp -o /tmp/ov11_03
 *   /tmp/ov11_03
 * ============================================================
 */
#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <fstream>
#include <memory>

// ---------- Angle 类：角度（度）----------
// 故意设计出"多条转换路径"，用来演示隐式转换的便利与危险。
class Angle {
private:
    double deg_;                       // 角度制数值（度）

public:
    // 转换构造函数：只有一个参数 → 允许隐式转换 Angle a = 90.0;
    // 注意：目前没写 explicit，所以 90.0 可以"悄悄"变成 Angle。
    Angle(double deg = 0.0) : deg_(deg) {}

    // 转换运算符：Angle -> double（取角度数值）
    // 有了它，double d = a; 就能编译 —— 这是"类对象当内置类型用"的入口。
    operator double() const { return deg_; }

    // C++11 起转换运算符也可以加 explicit：
    // if (a) 这类"上下文转换"允许调用 explicit operator bool()，
    // 但 bool b = a; 这类"复制初始化"不允许 —— 挡住最隐晦的错误路径。
    explicit operator bool() const { return deg_ != 0.0; }
};

int main() {
    // ---------- 1. 转换构造函数：单参构造 = 隐式转换入口 ----------
    Angle a1(90.0);                    // 直接初始化：不涉及隐式转换
    Angle a2 = 45.0;                   // 复制初始化：45.0 隐式转换成 Angle(45.0)
    std::cout << "a2 的角度 = " << static_cast<double>(a2) << " 度\n";
    // 上面这种"= 右边不是同类型"的写法之所以合法，全因为构造函数只有一个参数。

    // ---------- 2. 转换运算符：Angle -> double ----------
    double d = a1;                     // 隐式调用 operator double()，d = 90.0
    std::cout << "double d = a1 → d = " << d << " 度\n";

    // ---------- 3. 隐式转换的危险一：静默截断 ----------
    // Angle(90.7) 先经 operator double() 变成 90.7，再窄化成 int → 90。
    // 关键：-Wall -Wextra -pedantic 全部打开也零警告（本机实测）——数据悄悄丢了。
    int i = Angle(90.7);
    std::cout << "int i = Angle(90.7) → i = " << i << "（小数被静默丢弃！）\n";

    // ---------- 4. 隐式转换的危险二：if(a) 的语义陷阱 ----------
    if (Angle(90.0))                   // 非零 → 真（走 explicit operator bool）
        std::cout << "if(Angle(90.0)) 为真\n";
    if (Angle(0.0))                    // 0 度角 → 假：语义上"0 度"可不是"不存在"
        std::cout << "if(Angle(0.0)) 为真\n";
    else
        std::cout << "if(Angle(0.0)) 为假 —— 0 度的角被当成了 false\n";

    // ---------- 5. explicit operator bool 的行业范例 ----------
    // std::unique_ptr 只有 explicit operator bool：if (p) 合法（上下文转换），
    // bool b = p; 非法（复制初始化）。这是现代 C++"安全判空"的标准做法。
    std::unique_ptr<int> p(new int(42));
    if (p)
        std::cout << "if(p)：unique_ptr 的 explicit operator bool 生效\n";
    // bool bp = p;    // 编译错误：explicit 禁止复制初始化（取消注释验证）

    // ---------- 6. explicit 构造函数（注释演示）----------
    // 若把构造函数改成  explicit Angle(double deg = 0.0); ：
    //   Angle a3 = 90.0;              // 编译错误：复制初始化不允许显式构造
    //   Angle a3(90.0);               // 合法：直接初始化
    //   Angle a3 = static_cast<Angle>(90.0);   // 合法：显式转换
    // C++ Core Guidelines C.46："默认把单参数构造函数声明为 explicit"。

    // ---------- 7. 歧义：多条隐式路径并存（注释演示）----------
    // struct Bad {
    //     operator int() const;
    //     operator double() const;
    // };
    // double x = Bad();               // 编译错误：ambiguous —— int 和 double 都可行，
    //                                 // 编译器拒绝"猜"。C++ Core Guidelines C.164：
    //                                 // "避免隐式转换运算符"正是为此。
    // 顺带说明本类的一个真实细节：Angle 同时有 operator double 和 explicit operator
    // bool。if(a) 走 operator bool（上下文转换只挑返回 bool 的转换函数，无歧义）；
    // 但 bool b = a; 会走 operator double → double → bool 编译通过 ——
    // 一个类里隐式路径多了就会互相"打架"，工程上应尽量只留一条。

    // ---------- 8. 真实案例：std::vector<bool> 的代理对象问题 ----------
    // vector<bool> 为省内存把每个元素压缩成 1 个位（8 百万个元素约 1 MB，
    // 而 vector<char> 要 8 MB）。代价：operator[] 不能返回 bool&（没有"位的地址"），
    // 只能返回一个代理对象 std::vector<bool>::reference。
    std::vector<bool> vb{true, false, true, false};
    auto x = vb[0];                    // x 的类型是 reference（代理），不是 bool！
    x = false;                         // 代理重载了 operator=：写穿回 vb[0]
    std::cout << "x = false 后：vb[0] = " << vb[0] << "（代理写穿生效）\n";
    bool y = vb[1];                    // 经隐式 operator bool() 拷成真 bool（副本）
    y = true;                          // 改副本
    std::cout << "y = true 后：y = " << y << "（副本），vb[1] = " << vb[1]
              << "（原值不动）\n";
    std::cout << "sizeof(vector<bool>::reference) = "
              << sizeof(std::vector<bool>::reference)
              << " 字节（libstdc++/x86-64：8 字节指针 + 8 字节位掩码）\n";
    // bool& r = vb[0];   // 编译错误：代理对象不能绑定到 bool& —— vector<bool>
    //                     // 因此被业界称为"该给它的特化"，见 16-string与STL 深化。

    // ---------- 9. chrono 的现代设计：无损才隐式 ----------
    // std::chrono 的转换构造函数本身是隐式的，但标准用 SFINAE 限定：
    // 只有"不丢精度的转换"才参与隐式转换（1 分钟恰好是 60 秒 → 隐式合法）；
    // 会截断的转换（90 秒 → 1.5 分钟）必须显式写 duration_cast ——
    // 这是标准库对隐式转换的最新态度：默认显式 / 有条件隐式。
    using namespace std::chrono;
    seconds s = minutes(1);            // 无损：1 分钟 = 60 秒，隐式转换（实测编译通过）
    std::cout << "seconds s = minutes(1) → s = " << s.count() << " 秒\n";
    // minutes m = seconds(90);        // 编译错误：90 秒 = 1.5 分钟会截断，拒绝隐式
    minutes m2 = duration_cast<minutes>(seconds(90));   // 显式转换，截断为 1
    std::cout << "duration_cast<minutes>(90s) = " << m2.count() << " 分钟\n";

    // ---------- 10. 标准库自己的 explicit 用法（libstdc++ 15 头文件实测）----------
    // std::string 的 basic_string(const char*) 故意不写 explicit：
    // std::string s = "hello"; 是公认惯用法，安全又常用 → 保留隐式。
    std::string str = "hello";
    // std::ifstream 的构造（const char* 与 std::string 两个重载）都写了 explicit：
    // std::ifstream f2 = "a.txt"; 编译失败 → 必须直接初始化，防止"顺手打开文件"。
    std::ifstream fin("no_such_file.txt");   // 直接初始化合法；文件不存在 → is_open = 0
    std::cout << "std::string 隐式构造 OK（str = " << str << "）；"
              << "ifstream 直接初始化 OK（is_open = " << fin.is_open()
              << "，同名隐式写法被 explicit 挡住）\n";

    // ---------- 11. 为什么说"默认隐式转换是历史包袱" ----------
    // C 语言没有类和运算符重载，靠大量隐式转换（int→double、char→int…）让代码好写；
    // C++98 为兼容 C 继承了这套宽松规则，但类类型也参与进来后就成了隐患：
    // 1999 年 NASA 火星气候探测者号 —— 地面软件输出英制冲量单位（lbf·s），
    // 导航软件按公制（N·s）读取，单位换算错误导致轨道过低，探测器坠入火星大气烧毁，
    // 直接损失约 1.25 亿美元（NASA 事故调查报告；总任务成本约 3.27 亿美元）。
    // explicit 就是 C++ 对这段历史债务的补救：C++98 先给构造函数，
    // C++11 再给转换运算符，现代准则（C.46 / C.164）建议"能显式就显式"。
    std::cout << "程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 03_类型转换.cpp -o /tmp/ov11_03
   编译结果：零警告通过（g++ 15.2 / Ubuntu 26.04 / x86-64）
   运行输出（本机实测，重定向自真实执行）：
   a2 的角度 = 45 度
   double d = a1 → d = 90 度
   int i = Angle(90.7) → i = 90（小数被静默丢弃！）
   if(Angle(90.0)) 为真
   if(Angle(0.0)) 为假 —— 0 度的角被当成了 false
   if(p)：unique_ptr 的 explicit operator bool 生效
   x = false 后：vb[0] = 0（代理写穿生效）
   y = true 后：y = 1（副本），vb[1] = 0（原值不动）
   sizeof(vector<bool>::reference) = 16 字节（libstdc++/x86-64：8 字节指针 + 8 字节位掩码）
   seconds s = minutes(1) → s = 60 秒
   duration_cast<minutes>(90s) = 1 分钟
   std::string 隐式构造 OK（str = hello）；ifstream 直接初始化 OK（is_open = 0，同名隐式写法被 explicit 挡住）
   程序正常结束。

   逐行解析（结合知识点）：
   - "a2 的角度 = 45 度"：Angle a2 = 45.0; 能编译，就是因为单参构造函数是隐式入口
     （转换构造函数）。若写成 explicit Angle(...)，这一行立刻编译失败。
   - "double d = a1 → d = 90 度"：operator double() 让 Angle 能当 double 用 ——
     转换运算符的正面价值（数学库、单位换算库常用）。
   - "int i = Angle(90.7) → i = 90（小数被静默丢弃！）"：实测在 -Wall -Wextra
     -pedantic 全开下零警告。90.7 → double → int 两次隐式转换，数据损失无人报警 ——
     这就是隐式转换最阴险的地方。
   - "if(Angle(90.0)) 为真 / if(Angle(0.0)) 为假"：0 度角被判成 false。
     "0 度"在语义上是合法角度，却与"不存在"混为一谈 —— 判空逻辑被转换运算符劫持。
   - "if(p)：unique_ptr 的 explicit operator bool 生效"：C++11 的上下文转换允许
     explicit operator bool 用于 if，同时挡掉 bool b = p 的隐式拷贝 —— 现代判空范式。
   - "x = false 后：vb[0] = 0（代理写穿生效）"：auto x = vb[0] 得到的不是 bool 而是
     代理对象 reference，x = false 通过代理的 operator= 直接改写 vb[0]。
   - "y = true 后：y = 1（副本），vb[1] = 0（原值不动）"：bool y = vb[1] 是经过隐式
     operator bool() 拷出来的真 bool，y = true 只改副本 —— 同一行下标代码两种语义，
     正是代理对象问题（历史包袱 + 转换运算符共同造成）。
   - "sizeof(vector<bool>::reference) = 16 字节"：x86-64 下代理 = 8 字节数据指针
     + 8 字节位掩码，实测数值，比一个 bool（1 字节）大 16 倍 —— 省内存的代价。
   - "seconds s = minutes(1) → s = 60 秒"：chrono 允许无损隐式转换（1 分钟恰为 60 秒）。
   - "duration_cast<minutes>(90s) = 1 分钟"：90 秒 = 1.5 分钟会截断，隐式被拒，
     必须显式 duration_cast —— 标准库用 SFINAE 实现了"无损才隐式"。
   - "std::string 隐式构造 OK / ifstream 直接初始化 OK（is_open = 0）"：同一个标准库，
     string 保留隐式（安全常用），fstream 用 explicit 挡住（防止意外打开文件）——
     这就是 explicit 的正确用法：只关掉"危险/可疑"的转换，不搞一刀切。
   - 第 11 节注释：NASA 火星气候探测者号（1999）因单位换算错误坠毁、损失约 1.25
     亿美元，是"隐式转换放任不管"最惨痛的行业案例；explicit 从 C++98 到 C++11
     逐步扩大覆盖，正是 C++ 对历史债务的修补过程。 */
