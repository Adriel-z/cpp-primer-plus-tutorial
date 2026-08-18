/*
 * ============================================================
 * 02_new与类的配合.cpp —— new/delete 与类：构造析构的完整闭环
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 12 章 类和动态内存分配
 * 学习目标：
 *   1. new 创建对象：构造发生在堆上、返回指针；delete 触发析构
 *   2. new[] / delete[] 对象数组：N 次构造 ↔ N 次析构，严格配对
 *   3. 用动态数组实现 Stack（栈）容器类 —— 类内动态内存管理的完整正确姿势
 *   4. 观察"对象在栈上、数据在堆上"的经典布局，以及扩容翻倍的真实规律
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 02_new与类的配合.cpp -o /tmp/c12_02.bin
 *   /tmp/c12_02.bin
 * ============================================================
 */
#include <iostream>   // std::cout
#include <cstddef>    // size_t

// ================= 第 1 部分：观察 new/delete 与类 =================
// 极简的二维点类：构造/析构函数打印日志，让我们"看见"对象的生命周期
class Point {
public:
    // 构造函数（带默认实参 → 兼作默认构造，new[] 要求类有默认构造）
    Point(int x = 0, int y = 0) : x_(x), y_(y) {
        std::cout << "  [Point 构造] (" << x_ << ',' << y_ << ") @ "
                  << static_cast<const void*>(this) << '\n';
    }
    // 析构函数：对象消亡时自动调用（栈对象在离开作用域时、堆对象在 delete 时）
    ~Point() {
        std::cout << "  [Point 析构] (" << x_ << ',' << y_ << ") @ "
                  << static_cast<const void*>(this) << '\n';
    }
private:
    int x_;   // 横坐标
    int y_;   // 纵坐标
};

// ================= 第 2 部分：Stack —— 动态数组版栈容器 =================
// 栈（后进先出 LIFO）：用"动态数组"实现，容量不够时自动翻倍扩容。
// 本类拥有动态内存成员 data_，所以必须实现三法则（详见 01 例程）。
class Stack {
public:
    // ---- 构造函数：初始容量 4（太小频繁扩容，太大浪费内存）----
    explicit Stack(size_t cap = 4) : data_(new int[cap]), size_(0), cap_(cap) {
        std::cout << "  [Stack 构造] 分配容量 " << cap_ << " 的数组 @ "
                  << static_cast<const void*>(data_) << '\n';
    }
    // ---- 析构函数：释放动态数组（三法则之一）----
    ~Stack() {
        std::cout << "  [Stack 析构] 释放数组 @ "
                  << static_cast<const void*>(data_)
                  << "（还剩 " << size_ << " 个元素）\n";
        delete[] data_;    // new[] 配 delete[]，配对铁律
    }
    // ---- 拷贝构造：深拷贝（三法则之二）----
    Stack(const Stack& other) : size_(other.size_), cap_(other.cap_) {
        data_ = new int[cap_];                // 为副本分配独立内存
        for (size_t i = 0; i < size_; ++i) {  // 逐个复制元素
            data_[i] = other.data_[i];
        }
        std::cout << "  [Stack 拷贝构造] 深拷贝 " << size_
                  << " 个元素，容量 " << cap_ << '\n';
    }
    // ---- 拷贝赋值：先分配新的、再释放旧的（三法则之三，异常安全）----
    Stack& operator=(const Stack& other) {
        if (this != &other) {                 // 自赋值防护
            int* newData = new int[other.cap_];   // 先分配新数组
            for (size_t i = 0; i < other.size_; ++i) {
                newData[i] = other.data_[i];      // 复制元素
            }
            delete[] data_;                   // 再释放旧数组
            data_ = newData;                  // 换上新指针
            size_ = other.size_;
            cap_ = other.cap_;
            std::cout << "  [Stack 拷贝赋值] 深拷贝 " << size_ << " 个元素\n";
        }
        return *this;                         // 返回引用支持链式赋值
    }
    // ---- 压栈：容量满则翻倍扩容 ----
    void push(int v) {
        if (size_ == cap_) {                  // 满了？
            grow();                           // 扩容（容量 ×2）
        }
        data_[size_] = v;                     // 放到栈顶位置
        ++size_;                              // 元素个数 +1
    }
    // ---- 弹栈：空栈返回 false，成功则把栈顶弹出到 out ----
    bool pop(int& out) {
        if (isEmpty()) {                      // 空栈不能弹
            return false;
        }
        out = data_[--size_];                 // 取栈顶（size_ 先减 1）
        return true;
    }
    // ---- 判断空栈 ----
    bool isEmpty() const { return size_ == 0; }
    // ---- 打印内部状态与全部元素（栈底 → 栈顶）----
    void print() const {
        std::cout << "  Stack[size=" << size_ << ", cap=" << cap_ << "] 栈底→栈顶: ";
        for (size_t i = 0; i < size_; ++i) {
            std::cout << data_[i] << ' ';
        }
        std::cout << '\n';
    }
private:
    int* data_;      // 指向堆上的动态数组（栈元素的存储区）
    size_t size_;    // 当前元素个数
    size_t cap_;     // 容量：已分配的数组长度
    // 扩容：容量翻倍并搬移元素 —— libstdc++ 的 std::vector 扩容因子同样是 2
    void grow() {
        size_t newCap = cap_ * 2;             // 新容量 = 旧容量 ×2
        int* newData = new int[newCap];       // 分配新数组
        for (size_t i = 0; i < size_; ++i) {  // 搬移旧元素（逐个复制）
            newData[i] = data_[i];
        }
        delete[] data_;                       // 释放旧数组
        data_ = newData;                      // 指向新数组
        cap_ = newCap;
        std::cout << "  [扩容] 容量 " << (cap_ / 2) << " → " << cap_ << '\n';
    }
};

int main() {
    // ---------- 1. new 创建单个对象 ----------
    std::cout << "===== 1. new 创建对象：构造发生在堆上 =====\n";
    Point p1(1, 2);              // 栈对象：构造在 main 的栈帧里
    Point* hp = new Point(3, 4); // 堆对象：new 先分配堆内存，再调用构造函数
    std::cout << "  堆对象地址 = " << static_cast<const void*>(hp)
              << "，栈对象地址 = " << static_cast<const void*>(&p1) << '\n';
    delete hp;                   // delete 先调用析构函数，再把堆内存归还
    std::cout << "  delete 后 hp 指向的内存已归还（生产代码应立即 hp = nullptr）\n";
    // 注意：栈对象 p1 此刻还没析构 —— 它要等 main 结束才析构（见输出最后一行）

    // ---------- 2. new[] 创建对象数组 ----------
    std::cout << "\n===== 2. new[] 对象数组：N 次构造 ↔ N 次析构 =====\n";
    Point* arr = new Point[3];   // 连续调用 3 次默认构造（Point 的默认实参使其合法）
    delete[] arr;                // 连续调用 3 次析构（逆序）—— 必须与 new[] 配对！
    std::cout << "  3 次构造 ↔ 3 次析构，一一配对；new[] 配 delete[]，绝不混用\n";

    // ---------- 3. Stack 容器类 ----------
    std::cout << "\n===== 3. Stack：动态数组栈（对象在栈上、数据在堆上） =====\n";
    {
        Stack s;                 // 构造：容量 4 的动态数组
        std::cout << "  初始："; s.print();
        for (int i = 1; i <= 17; ++i) {   // 压入 1..17
            s.push(i);
        }                       // 17 > 4，触发 4→8→16→32 三次扩容
        std::cout << "  压入 1..17 后："; s.print();

        Stack s2(s);             // 拷贝构造：深拷贝（三法则）
        int v = 0;
        s2.pop(v);               // 从副本弹出栈顶
        std::cout << "  从副本 s2 弹出 " << v << "，原栈 s 不受影响："; s.print();

        Stack s3;                // 构造
        s3 = s;                  // 拷贝赋值：深拷贝
        std::cout << "  拷贝赋值后的 s3："; s3.print();

        std::cout << "  逐个弹出直到空栈：";
        while (s.pop(v)) {       // 弹出全部元素（后进先出：17 → 1）
            std::cout << v << ' ';
        }
        std::cout << "\n  弹空后 isEmpty() = " << (s.isEmpty() ? "true" : "false")
                  << "，再 pop 返回 " << (s.pop(v) ? "true" : "false") << '\n';
    }   // s3、s2、s 在此析构：各自 delete[] 自己的数组 —— 无双重释放
    std::cout << "  作用域结束：3 个 Stack 各自释放内存，无泄漏、无双重释放\n";
    // p1（栈对象）此刻才析构 —— 见输出最末一行，印证"栈对象在作用域结束时才消亡"
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：
   g++ -std=c++17 -Wall -Wextra -pedantic 02_new与类的配合.cpp -o /tmp/c12_02.bin
   （零警告通过）
   运行输出（本机实测；地址每次运行略有不同）：
   ===== 1. new 创建对象：构造发生在堆上 =====
     [Point 构造] (1,2) @ 0x7ffc88d738b8
     [Point 构造] (3,4) @ 0x57c75fffa030
     堆对象地址 = 0x57c75fffa030，栈对象地址 = 0x7ffc88d738b8
     [Point 析构] (3,4) @ 0x57c75fffa030
     delete 后 hp 指向的内存已归还（生产代码应立即 hp = nullptr）

   ===== 2. new[] 对象数组：N 次构造 ↔ N 次析构 =====
     [Point 构造] (0,0) @ 0x57c75fffa358
     [Point 构造] (0,0) @ 0x57c75fffa360
     [Point 构造] (0,0) @ 0x57c75fffa368
     [Point 析构] (0,0) @ 0x57c75fffa368
     [Point 析构] (0,0) @ 0x57c75fffa360
     [Point 析构] (0,0) @ 0x57c75fffa358
     3 次构造 ↔ 3 次析构，一一配对；new[] 配 delete[]，绝不混用

   ===== 3. Stack：动态数组栈（对象在栈上、数据在堆上） =====
     [Stack 构造] 分配容量 4 的数组 @ 0x57c75fffa030
     初始：  Stack[size=0, cap=4] 栈底→栈顶:
     [扩容] 容量 4 → 8
     [扩容] 容量 8 → 16
     [扩容] 容量 16 → 32
     压入 1..17 后：  Stack[size=17, cap=32] 栈底→栈顶: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17
     [Stack 拷贝构造] 深拷贝 17 个元素，容量 32
     从副本 s2 弹出 17，原栈 s 不受影响：  Stack[size=17, cap=32] 栈底→栈顶: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17
     [Stack 构造] 分配容量 4 的数组 @ 0x57c75fffa030
     [Stack 拷贝赋值] 深拷贝 17 个元素
     拷贝赋值后的 s3：  Stack[size=17, cap=32] 栈底→栈顶: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17
     逐个弹出直到空栈：17 16 15 14 13 12 11 10 9 8 7 6 5 4 3 2 1
     弹空后 isEmpty() = true，再 pop 返回 false
     [Stack 析构] 释放数组 @ 0x57c75fffa4f0（还剩 17 个元素）
     [Stack 析构] 释放数组 @ 0x57c75fffa460（还剩 16 个元素）
     [Stack 析构] 释放数组 @ 0x57c75fffa3d0（还剩 0 个元素）
     作用域结束：3 个 Stack 各自释放内存，无泄漏、无双重释放
     [Point 析构] (1,2) @ 0x7ffc88d738b8

   逐行解析（结合知识点）：
   - "堆对象地址 = 0x57c75fffa030，栈对象地址 = 0x7ffc88d738b8"：
     两类对象住在地理位置完全不同的虚拟地址区（堆在低位 0x57...，栈在高位
     0x7ffc...，与 01-指针/04 例程的实测一致）。栈对象 p1 的析构出现在输出
     最末 —— 它由编译器在 main 结束时自动回收；堆对象 hp 则在 delete 的
     那一行立刻析构（"[Point 析构] (3,4)"紧随 delete 打印）——这就是
     "谁负责、何时回收"的本质区别：栈对象 = 编译器管，堆对象 = 你管。
   - new[] 的 3 次构造地址 0x...a358 / a360 / a368 连续，间隔 0x8：
     每个 Point 恰好 8 字节（两个 int），数组在堆上是连续一块内存，
     构造/析构按元素逐个进行；析构顺序与构造相反（a368 → a360 → a358）。
   - 堆地址复用（重要细节）：delete hp 释放的 0x...a030 块，随后被
     Stack s 的 new int[4] 原样复用（两者请求字节数相近，落在同一个
     tcache 大小类）；s 扩容时释放的旧数组地址又被 s3 的数组复用。
     这说明堆管理器会优先复用刚释放的空闲块 —— 所以"释放后立即置空
     指针"才如此重要：否则悬垂指针会指向一块"被重新分配出去"的内存。
   - 扩容日志 "4 → 8 → 16 → 32" 呈 2 倍增长：压入第 5、9、17 个元素时
     各触发一次扩容。这与 libstdc++ 的 std::vector 扩容因子（2）完全一致 ——
     翻倍扩容使均摊插入代价为 O(1)（每次扩容的搬移成本被摊到后续所有
     插入上），这是动态数组类容器的行业标准做法。
   - 拷贝构造/拷贝赋值日志证实 Stack 的深拷贝正确：从副本 s2 弹出 17 后，
     原栈 s 仍是 17 个元素 —— 两个对象各管各的数组（三法则生效）。
   - "逐个弹出直到空栈：17 16 ... 1"：后进先出（LIFO）语义一目了然。
   - 三条 [Stack 析构] 依次对应 s3（17 元素）、s2（16 元素）、s（0 元素），
     与构造顺序（s → s2 → s3）相反 —— 后构造的先析构；每个析构都打印并
     释放自己的数组。与 01 例程的浅拷贝灾难形成对照：有正确的三法则，
     N 个对象就恰好释放 N 块内存，账目永远对得上。 */
