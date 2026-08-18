/*
 * ============================================================
 * 02_多态与虚函数.cpp —— 虚函数、动态绑定与虚表机制
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 13 章《类继承》—— 多态与虚函数
 * 本文件演示：
 *   1. 虚函数与动态绑定：基类指针/引用指向派生类对象，调用虚函数走派生类版本
 *   2. 虚表机制：含虚函数的类每个对象多一个 vptr（x86-64 上 8 字节）；
 *      虚表(vtable)在编译期生成、每类一张、存于只读数据段 —— sizeof 实测验证
 *   3. 虚析构为什么必须：基类指针 delete 派生类对象时，非虚析构只调基类析构
 *      → 派生类资源泄漏（用真实日志演示"泄漏探测器"计数）
 *   4. override 关键字（C++11）：编译期检查签名，防止"本想覆盖却写成重载"
 *   5. 对象切割(slicing)：按值传参丢掉派生类部分的真实演示
 * 真实场景：图形系统 —— Shape → Circle / Rectangle，各自实现面积公式
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 02_多态与虚函数.cpp -o /tmp/02_多态与虚函数.bin
 *   /tmp/02_多态与虚函数.bin
 * ============================================================
 */
#include <iostream>
#include <string>
#include <vector>

// =====================================================================
// 1. 基类 Shape（图形）：抽象"所有图形都能算面积"这个共性
// =====================================================================
class Shape {
public:
    Shape(const std::string& name) : m_name(name) {}

    // 虚函数：virtual 告诉编译器"调用时按对象实际类型在运行时决定用哪个版本"
    // 基类给一个默认实现（返回 0）："未指定形状的图形"面积没有意义
    virtual double area() const { return 0.0; }

    // 虚析构函数：为什么必须是 virtual？见演示 5（基类指针 delete 派生类对象的泄漏）
    virtual ~Shape() {
        std::cout << "  [Shape 析构] " << m_name << "\n";
    }

    // 非虚的普通成员函数：按指针静态类型调用（对比 area() 的动态绑定）
    const std::string& name() const { return m_name; }

private:
    std::string m_name;    // 基类数据成员：每个派生类对象都"继承"一份
};

// =====================================================================
// 2. 派生类：各自实现面积公式
// =====================================================================
class Circle : public Shape {
public:
    // 基类有构造函数（需要名字），派生类必须通过初始化列表把它接上
    Circle(const std::string& name, double r) : Shape(name), m_r(r) {}

    // override（C++11）：声明"我要覆盖基类的虚函数"，编译器检查签名是否完全一致
    // 若写错（漏 const、参数类型错、返回值不兼容），编译直接报错 —— 防呆神器
    double area() const override { return 3.14159 * m_r * m_r; }   // 圆面积 S = πr²

    ~Circle() override {
        std::cout << "  [Circle 析构] 圆（半径 " << m_r << "）\n";
    }

private:
    double m_r;            // 半径
};

class Rectangle : public Shape {
public:
    Rectangle(const std::string& name, double w, double h)
        : Shape(name), m_w(w), m_h(h) {}

    double area() const override { return m_w * m_h; }             // 矩形面积 S = 长 × 宽

    ~Rectangle() override {
        std::cout << "  [Rectangle 析构] 矩形（" << m_w << " × " << m_h << "）\n";
    }

private:
    double m_w;            // 宽
    double m_h;            // 高
};

// 空类（没有任何成员、也没有虚函数）：用于对比"vptr 让对象变大多少"
class EmptyNoVirtual {};

// 按值传参函数：专门演示"对象切割"(slicing) 陷阱
void showAreaByValue(Shape s) {
    std::cout << "  函数内 s.area() = " << s.area() << "\n";
}

// =====================================================================
// 3. 虚析构演示专用的两个继承体系（对比组）
// =====================================================================
// 全局计数器：模拟"内存泄漏探测器"，统计仍存活的数据缓冲区个数
int g_liveBuffers = 0;

// ---- 反面教材：非虚析构的继承体系 ----
class BadBase {
public:
    ~BadBase() { std::cout << "  [BadBase 析构] 执行了\n"; }      // 注意：没有 virtual！
};

class BadDerived : public BadBase {
public:
    BadDerived() {
        m_buffer = new char[1024];      // 派生类申请 1KB 堆内存（真实资源）
        ++g_liveBuffers;
        std::cout << "  [BadDerived 构造] 申请了 1024 字节堆内存\n";
    }
    ~BadDerived() {
        delete[] m_buffer;              // 释放资源
        --g_liveBuffers;
        std::cout << "  [BadDerived 析构] 已释放堆内存\n";
    }
private:
    char* m_buffer;
};

// ---- 正面教材：虚析构的继承体系（代码与 Bad 版几乎一样，只多了 virtual） ----
class GoodBase {
public:
    virtual ~GoodBase() { std::cout << "  [GoodBase 析构] 执行了\n"; }
};

class GoodDerived : public GoodBase {
public:
    GoodDerived() {
        m_buffer = new char[1024];
        ++g_liveBuffers;
        std::cout << "  [GoodDerived 构造] 申请了 1024 字节堆内存\n";
    }
    ~GoodDerived() override {
        delete[] m_buffer;
        --g_liveBuffers;
        std::cout << "  [GoodDerived 析构] 已释放堆内存\n";
    }
private:
    char* m_buffer;
};

int main() {
    std::cout << "========== 演示 1：虚函数与动态绑定（基类指针） ==========\n";
    Circle c("小圆", 5.0);                       // 半径 5 的圆
    Rectangle r("宽矩形", 4.0, 7.0);             // 4 × 7 的矩形

    // 用基类指针数组装"不同类型的图形" —— 只有继承 + 虚函数才能做到
    std::vector<Shape*> shapes = {&c, &r};
    for (Shape* p : shapes) {
        // p 的静态类型是 Shape*，但 area() 是虚函数：
        // 运行时根据 p 实际指向的对象类型（Circle 还是 Rectangle）决定调用哪个版本
        std::cout << "  " << p->name() << " 的面积 = " << p->area() << "\n";
    }

    std::cout << "\n========== 演示 2：动态绑定（基类引用） ==========\n";
    Shape& ref = c;                              // 引用同样支持多态（引用就是"别名"）
    std::cout << "  Shape& ref = c 后，ref.area() = " << ref.area()
              << "（走的是 Circle 的版本）\n";

    std::cout << "\n========== 演示 3：虚表机制 —— sizeof 实测 ==========\n";
    // 关键事实（Itanium C++ ABI，Linux x86-64 上 g++ / clang 都遵循）：
    // ① 类中只要有 ≥1 个虚函数，每个对象就多一个隐藏成员 vptr（虚表指针），
    //    本机 64 位 → 8 字节，放在对象最前面（偏移 0）；
    // ② vptr 指向的"虚表"(vtable) 在编译期生成、每类一张、存于只读数据段(.rodata)，
    //    表中按声明顺序记录该类所有虚函数的地址 —— 同一类的所有对象共享这一张表；
    // ③ 动态绑定 = 运行时先取对象 vptr → 查虚表 → 间接调用，比直接调用多一次寻址
    //    （现代编译器在能确定动态类型时会"去虚化"优化，但原理不变）。
    std::cout << "  sizeof(EmptyNoVirtual) = " << sizeof(EmptyNoVirtual)
              << "（空类 1 字节：保证每个对象的地址唯一）\n";
    std::cout << "  sizeof(Shape)     = " << sizeof(Shape)     << " 字节（vptr 8 + m_name 32）\n";
    std::cout << "  sizeof(Circle)    = " << sizeof(Circle)    << " 字节\n";
    std::cout << "  sizeof(Rectangle) = " << sizeof(Rectangle) << " 字节\n";
    std::cout << "  Circle - Shape    = " << sizeof(Circle) - sizeof(Shape)
              << " 字节（派生类新增的半径 double）\n";

    std::cout << "\n========== 演示 4：对象切割（slicing）陷阱 ==========\n";
    showAreaByValue(c);                          // 按值传参：Circle 被"切"成 Shape 再拷贝
    std::cout << "  直接调 c.area()  = " << c.area() << "（没被切，正常走 Circle 版本）\n";

    std::cout << "\n========== 演示 5：虚析构为什么必须（真实泄漏日志） ==========\n";
    std::cout << "  --- 反面教材：非虚析构 ---\n";
    {
        BadBase* p = new BadDerived();           // 基类指针指向派生类对象
        // 注意：本演示的 BadBase 没有任何虚函数（非多态类），所以 g++ 不会触发
        // -Wdelete-non-virtual-dtor 警告（该警告只针对"多态类 + 非虚析构"）。
        // 但 delete 基类指针仍是经典错误：析构按静态类型静态绑定 → 派生类析构不执行；
        // 若基类是多态类且析构非虚，g++ 会直接警告（真实警告文本见末尾编译期错误演示）
        delete p;
        // ❌ 只调用了 BadBase 的析构！因为析构不是虚函数：delete 时按静态类型 BadBase
        //    决定调用哪个析构 —— BadDerived 的析构从未执行 → m_buffer 泄漏
        std::cout << "  delete 后仍存活的缓冲区数 = " << g_liveBuffers
                  << "（BadDerived 析构没执行 → 1024 字节泄漏！）\n";
    }
    std::cout << "  --- 正面教材：虚析构 ---\n";
    {
        g_liveBuffers = 0;                     // 清零计数器：独立演示本组的"申请→释放"
        GoodBase* p = new GoodDerived();
        delete p;                                // ✅ 动态绑定到 GoodDerived 的析构
        std::cout << "  delete 后仍存活的缓冲区数 = " << g_liveBuffers
                  << "（资源全部释放，无泄漏）\n";
    }

    std::cout << "\n========== 演示 6：override 关键字防呆 ==========\n";
    std::cout << "  Circle::area 声明了 override，编译器已确认签名与基类完全一致。\n";
    std::cout << "  如果把签名写错（例如漏掉 const），override 会立刻报编译错误，\n";
    std::cout << "  真实报错文本见本文件末尾的\"编译期错误演示\"块。\n";

    std::cout << "\n程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：
   g++ -std=c++17 -Wall -Wextra -pedantic 02_多态与虚函数.cpp -o /tmp/02_多态与虚函数.bin
   （本机实测：g++ 15.2.0 / Ubuntu 26.04 / x86-64，零警告零错误通过）

   运行输出（本机实测：g++ 15.2.0 / Ubuntu 26.04 / x86-64）：
   ========== 演示 1：虚函数与动态绑定（基类指针） ==========
     小圆 的面积 = 78.5397
     宽矩形 的面积 = 28

   ========== 演示 2：动态绑定（基类引用） ==========
     Shape& ref = c 后，ref.area() = 78.5397（走的是 Circle 的版本）

   ========== 演示 3：虚表机制 —— sizeof 实测 ==========
     sizeof(EmptyNoVirtual) = 1（空类 1 字节：保证每个对象的地址唯一）
     sizeof(Shape)     = 40 字节（vptr 8 + m_name 32）
     sizeof(Circle)    = 48 字节
     sizeof(Rectangle) = 56 字节
     Circle - Shape    = 8 字节（派生类新增的半径 double）

   ========== 演示 4：对象切割（slicing）陷阱 ==========
     函数内 s.area() = 0
     [Shape 析构] 小圆
     直接调 c.area()  = 78.5397（没被切，正常走 Circle 版本）

   ========== 演示 5：虚析构为什么必须（真实泄漏日志） ==========
     --- 反面教材：非虚析构 ---
     [BadDerived 构造] 申请了 1024 字节堆内存
     [BadBase 析构] 执行了
     delete 后仍存活的缓冲区数 = 1（BadDerived 析构没执行 → 1024 字节泄漏！）
     --- 正面教材：虚析构 ---
     [GoodDerived 构造] 申请了 1024 字节堆内存
     [GoodDerived 析构] 已释放堆内存
     [GoodBase 析构] 执行了
     delete 后仍存活的缓冲区数 = 0（资源全部释放，无泄漏）

   ========== 演示 6：override 关键字防呆 ==========
     Circle::area 声明了 override，编译器已确认签名与基类完全一致。
     如果把签名写错（例如漏掉 const），override 会立刻报编译错误，
     真实报错文本见本文件末尾的"编译期错误演示"块。

   程序正常结束。
     [Rectangle 析构] 矩形（4 × 7）
     [Shape 析构] 宽矩形
     [Circle 析构] 圆（半径 5）
     [Shape 析构] 小圆

   逐行解析（结合知识点）：
   - 演示 1：同一个 for 循环、同一个 Shape* p，两次调用 p->area() 却得到不同结果：
     78.5397 与 28。p 的静态类型都是 Shape*，但运行时 p 分别指向 Circle 和 Rectangle，
     area() 是虚函数 → 编译器生成"运行时按实际类型查虚表"的间接调用（动态绑定）。
     "78.5397" = πr² = 3.14159 × 5² = 78.53975，iostream 默认 6 位有效数字显示成
     78.5397（数学事实 π ≈ 3.141592653589793，教学用 6 位近似 3.14159 足够）。
     "28" = 4 × 7，矩形面积精确值。
   - 演示 2：基类引用同样触发动态绑定（引用在底层就是指针的语法糖）。
   - 演示 3（虚表机制的核心实测）：
     · sizeof(EmptyNoVirtual) = 1：C++ 标准规定空类对象必须占非零大小（1 字节），
       否则两个空对象会拥有相同地址。这个 1 字节与虚函数无关，先记住"没有虚函数
       就没有 vptr"。
     · sizeof(Shape) = 40 = 8（vptr）+ 32（std::string，libstdc++ 的 SSO 实现）。
       Shape 只有 1 个虚函数，对象就多出 8 字节 —— 这就是 vptr 的身价。
     · sizeof(Circle) = 48 = 40 + 8（double m_r）；sizeof(Rectangle) = 56 = 40 + 16
       （两个 double）。"Circle - Shape = 8 字节"恰好等于 sizeof(double)，
       说明派生类新增数据成员后没有额外对齐填充（40 本来就是 8 的倍数）。
     · 数字背后的机制（Itanium C++ ABI，Linux x86-64 上 g++/clang 通用）：
       vptr 在对象偏移 0 处，指向本类的虚表；虚表在编译期生成、每类一张、
       存于只读数据段(.rodata)，同一类的所有对象共享同一张表 —— 所以 100 万个
       Circle 对象也只有 1 张 Circle 虚表，每个对象只多花 8 字节的 vptr。
   - 演示 4（对象切割，面试高频陷阱）：按值传参时实参 c 被拷贝成参数 s，
     拷贝构造只复制"Shape 部分"，拷贝出来的 vptr 指向 Shape 的虚表 → 函数内
     s.area() 调用 Shape::area() 返回 0。紧跟着的 "[Shape 析构] 小圆" 正是这个
     切片副本在函数结束时被销毁（它的真实类型就是 Shape，所以只调 Shape 析构）。
     对比直接调 c.area() = 78.5397 正常。结论：多态必须通过指针或引用传递，
     绝不能按值传递 —— 这就是 C++ 里"对象切割"的真实后果。
   - 演示 5（虚析构为什么必须，面试必考）：
     · 反面教材：new BadDerived 后经 BadBase* delete，输出只有 [BadBase 析构]，
       BadDerived 析构体内的 delete[] 从未执行 → 泄漏探测器计数 = 1（1024 字节泄漏）。
       原因：析构函数不是虚函数时，delete 按指针的静态类型 BadBase 静态绑定调用
       析构 —— 派生类的析构根本没机会运行。若基类是多态类（有虚函数）且析构非虚，
       g++ 会给出 -Wdelete-non-virtual-dtor 警告（真实警告文本见末尾编译期错误演示）；
       本演示的 BadBase 无虚函数（非多态类），g++ 不警告，但 UB 与泄漏同样存在 ——
       这正是"非虚析构"危险的隐蔽之处。
     · 正面教材：只有基类析构加了 virtual，delete 就动态绑定到 GoodDerived 的析构：
       [GoodDerived 析构] → [GoodBase 析构]（派生类析构体执行完会自动调用基类析构），
       计数归 0，资源全部释放。
     · 工程铁律：基类只要有虚函数（尤其是打算用基类指针管理派生类对象），
       析构函数就必须是 virtual —— 否则 delete 基类指针就是未定义行为 + 资源泄漏。
   - 演示 6：override 是 C++11 引入的"防呆声明"：签名不匹配时编译器报错，
     而不是悄悄生成一个隐藏基类版本的新函数（重载），后者是经典 bug 来源。
   - 末尾 4 行析构日志：栈对象按创建逆序销毁（c 先创建、r 后创建，所以 r 先销毁）；
     且每个派生类析构执行完都会自动调用基类析构（[Shape 析构] 跟在后面）——
     与 01 例程的"析构顺序相反"规律完全一致。
   */

/* ===== 编译期错误演示（本机真实 g++ 15.2 报错/警告）===== */
/* ① override 签名写错（漏掉 const）：
     源码：struct B { virtual void f() const {} };
           struct D : B { void f() override {} };   // 派生类漏写 const
     报错：
       e2_override.cpp:2:21: error: ‘void D::f()’ marked ‘override’, but does not override
           2 | struct D : B { void f() override {} };
             |                     ^
       e2_override.cpp:1:25: warning: ‘virtual void B::f() const’ was hidden [-Woverloaded-virtual=]
           1 | struct B { virtual void f() const {} };
             |                         ^
       e2_override.cpp:2:21: note:   by ‘void D::f()’
     解读：签名不完全一致（少了 const）时，D::f() 根本不是对 B::f() 的覆盖，
     而是"隐藏"了基类版本的新函数。override 让编译器当场揭穿这个错误 ——
     没有 override 的话，这段代码能静默编译通过，运行时还调不到派生类版本
     （基类指针调用 f() 会走 const 版本），是极难排查的经典 bug。
   ② delete 非虚析构的多态类指针（-Wdelete-non-virtual-dtor 警告）：
     源码：struct BadBase { virtual void v() {} ~BadBase() {} };      // 多态类 + 非虚析构
           struct BadDerived : BadBase { char* b; ~BadDerived() { delete[] b; } };
           int main() { BadBase* p = new BadDerived(); delete p; }
     警告：
       e2_delete2.cpp:3:45: warning: deleting object of polymorphic class type
       ‘BadBase’ which has non-virtual destructor might cause undefined behavior
       [-Wdelete-non-virtual-dtor]
           3 | int main() { BadBase* p = new BadDerived(); delete p; }
             |                                             ^~~~~~~~
     解读：只要基类是多态类（有虚函数）且析构非虚，g++ 在 -Wall 下就会警告
     "might cause undefined behavior"。演示 5 里 BadBase 故意不写虚函数（非多态类），
     编译器无法自动发现危险 —— 所以"基类析构必须 virtual"这条铁律要靠程序员自觉，
     不能指望编译器兜底。
*/
