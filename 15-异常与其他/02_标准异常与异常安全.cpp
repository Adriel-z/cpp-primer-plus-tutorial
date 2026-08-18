// ============================================================================
// 02_标准异常与异常安全.cpp —— std::exception 体系、noexcept、异常安全、RAII
// 对应知识点：《C++ Primer Plus（第6版）》第15章「友元、异常和其他」之异常部分
// 学习目标：
//   1. std::exception 继承体系（runtime_error / out_of_range / bad_alloc…）与 what() 多态捕获；
//   2. noexcept：承诺不抛异常；析构函数默认 noexcept；
//   3. 异常安全三级别（基本/强/不抛出）并用代码实测"强保证"；
//   4. RAII 与异常安全：智能指针、锁在栈展开时自动释放（对比裸 new 手动释放的灾难写法）。
// 编译运行（必须零警告通过）：
//   g++ -std=c++17 -Wall -Wextra -pedantic 02_标准异常与异常安全.cpp -o /tmp/02_标准异常与异常安全.bin
//   /tmp/02_标准异常与异常安全.bin
// ============================================================================
#include <cstddef>    // std::size_t：无符号整数类型（vector 扩容演示用）
#include <exception>  // std::exception：所有标准异常的基类
#include <iostream>   // std::cout / std::endl：控制台输出
#include <limits>     // std::numeric_limits：获取整数类型的极值
#include <memory>     // std::unique_ptr：RAII 智能指针
#include <mutex>      // std::mutex / std::lock_guard：锁与 RAII 锁守卫
#include <new>        // std::bad_alloc：内存分配失败时抛出的标准异常
#include <stdexcept>  // std::runtime_error / std::logic_error / std::out_of_range
#include <string>     // std::string
#include <utility>    // std::declval：供 noexcept 运算符做编译期探测
#include <vector>     // std::vector：演示扩容失败与强异常安全

// ---------------------------------------------------------------------------
// 第 1 部分：std::exception 继承体系与 what()
// ---------------------------------------------------------------------------
// 标准异常的继承关系（定义在 <stdexcept> 与 <new> 中）：
//   std::exception                     （基类：所有标准异常的公共接口）
//    ├─ std::logic_error               （逻辑错误：程序 bug，理论上可修复）
//    │   ├─ std::invalid_argument      （参数非法）
//    │   ├─ std::length_error          （长度超限，如 string::resize 超 max_size）
//    │   └─ std::out_of_range          （越界，如 vector::at()）
//    ├─ std::runtime_error             （运行时错误：环境/输入导致，非代码 bug）
//    │   ├─ std::range_error           （结果超出可表示范围）
//    │   ├─ std::overflow_error        （算术上溢）
//    │   └─ std::underflow_error       （算术下溢）
//    └─ std::bad_alloc                 （内存分配失败，定义在 <new> 中）
// what() 是虚函数：用基类引用捕获后调用，会派发到真实类型的实现（多态）

// 统一用基类引用捕获三个不同的标准异常：验证多态让 what() 打印真实信息
void catchByBase() {
    try {
        throw std::runtime_error("打开数据库超时（运行时错误）");
    } catch (const std::exception& e) {  // 基类引用：能接住任何派生异常
        std::cout << "    runtime_error → what() = \"" << e.what() << "\"\n";
    }
    try {
        throw std::out_of_range("vector::at 下标越界（逻辑错误）");
    } catch (const std::exception& e) {
        std::cout << "    out_of_range → what() = \"" << e.what() << "\"\n";
    }
    try {
        throw std::logic_error("状态机进入非法状态（逻辑错误）");
    } catch (const std::exception& e) {
        std::cout << "    logic_error  → what() = \"" << e.what() << "\"\n";
    }
}

// ---------------------------------------------------------------------------
// 第 2 部分：noexcept —— 向编译器与调用者承诺"本函数绝不抛异常"
// ---------------------------------------------------------------------------
// noexcept 是"承诺"：声明为 noexcept 的函数若真抛异常 → std::terminate() 直接终止
// 进程（不进任何 catch）。好处：编译器敢放心优化（如 vector 扩容优先用不抛异常的移动构造）。

// 承诺不抛异常的函数：noexcept 说明符写在参数表后面
void noThrowFunc() noexcept {
    std::cout << "  noThrowFunc()：声明为 noexcept，编译器知道它不会抛\n";
}

// 没写 noexcept 的函数：可能抛异常，调用方要用 try/catch 处理
void mayThrowFunc() {
    std::cout << "  mayThrowFunc()：没写 noexcept，可能抛异常\n";
    throw std::runtime_error("mayThrowFunc 抛出的异常");  // 故意抛一个
}

struct DefaultDtor { ~DefaultDtor() {} };  // 手写空析构，但没写 noexcept

// ---------------------------------------------------------------------------
// 第 3 部分：异常安全三级别 + 实测"强保证"
// ---------------------------------------------------------------------------
// Herb Sutter《Exceptional C++》定义的三个级别（行业标准术语）：
//   1. 基本保证（basic）  ：异常发生后对象仍有效、资源不泄漏，但状态可能被改动；
//   2. 强保证（strong）   ：异常发生后对象保持原状（要么成功，要么"没发生过"）；
//   3. 不抛出保证（nothrow）：函数保证绝不抛异常（noexcept 就是这种承诺）。
// 标准库对 vector::push_back 的承诺：若元素拷贝/移动抛出异常，容器不变（强保证）。

// "拷贝必抛"的类型：模拟拷贝元素途中发生的不可控错误（如拷贝 1 亿个元素时内存不足）
struct Flaky {
    Flaky() = default;                     // 默认构造：正常
    Flaky(const Flaky&) {                  // 拷贝构造：故意抛异常
        throw std::runtime_error("Flaky 拷贝失败（模拟中途出错）");
    }
    // 显式默认化拷贝赋值：避免 -Wdeprecated-copy 警告（教学代码也要零警告）
    Flaky& operator=(const Flaky&) = default;
};

// 强保证实测：push_back 失败后，容器保持原状（size 不变）
void strongGuaranteeDemo() {
    std::vector<Flaky> v(2);       // 初始 2 个元素
    std::cout << "  push_back 前 v.size() = " << v.size() << "\n";
    try {
        v.push_back(Flaky());      // 尾插需要把元素拷进容器 → 拷贝抛异常
    } catch (const std::runtime_error& e) {
        std::cout << "  [捕获] " << e.what() << "\n";
    }
    // 强保证：push_back 失败后容器保持原状（size 仍为 2，不留下"半成品"）
    std::cout << "  push_back 失败后 v.size() = " << v.size()
              << "（强保证：失败 = 好像没发生过）\n";
}

// ---------------------------------------------------------------------------
// 第 4 部分：RAII 与异常安全 —— 资源释放交给局部对象的析构函数
// ---------------------------------------------------------------------------
// 灾难写法（反面教材）：裸 new + 手动 delete 在异常路径上必然漏释放
//     int* p = new int[65536];      // 堆上分配 256 KiB
//     use(p);                        // 若 use() 内部抛异常，delete[] p 永远执行不到
//     try   { use(p); }              // 用 try/catch 修补：每条路径都要记得 delete
//     catch (...) { delete[] p; throw; }   // 路径一多就失控，漏一条就泄漏一次
//     delete[] p;
// 正确做法：让"释放"成为局部对象析构的固有行为（RAII），异常发生时栈展开
// 自动调用析构函数，资源必然释放 —— 业务代码里根本不需要 try/catch。

// RAII 演示 1：unique_ptr —— 异常穿过时自动 delete[]，256 KiB 不泄漏
void raiiSmartPointerDemo() {
    std::unique_ptr<int[]> buf(new int[65536]);  // 256 KiB 堆内存（65536 × 4 字节）
    buf[0] = 42;                                  // 正常使用缓冲区
    throw std::runtime_error("RAII 函数中途出错"); // 故意抛异常
    // 栈展开：buf 析构 → 自动 delete[]，256 KiB 无一字节泄漏
}

// RAII 演示 2：lock_guard —— 持锁状态下抛异常也不会死锁
void raiiLockDemo() {
    static std::mutex mtx;                     // 静态互斥锁（演示用）
    {                                          // 故意开一个块作用域
        std::lock_guard<std::mutex> guard(mtx);  // 构造即上锁（RAII 上锁）
        std::cout << "  已持锁进入临界区\n";
        throw std::runtime_error("临界区内抛异常");  // 持锁状态下抛异常
        // 栈展开：guard 析构 → 自动 unlock → 其他线程不会永久阻塞（死锁）
    }
}

// 真实场景：vector 扩容需要重新分配更大的缓冲区；若分配失败，抛
// std::bad_alloc —— 且容器保持原状（强保证），这正是生产代码依赖的行为
void vectorGrowthDemo() {
    std::vector<char> v(16, 'x');   // 初始 16 字节
    std::cout << "  扩容前 size=" << v.size() << " capacity=" << v.capacity() << "\n";
    try {
        // 要求扩到约 2^63-1 字节：operator new 直接拒绝（远超可寻址范围）→ 抛
        // std::bad_alloc。真实项目通常是"内存真的不够"才走到这；且 Linux 默认
        // overcommit 下物理内存耗尽时进程常先被 OOM killer 杀死而非抛 bad_alloc。
        v.resize(static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()));
    } catch (const std::bad_alloc& e) {  // 捕获标准库内存分配异常
        std::cout << "  [捕获 std::bad_alloc] " << e.what() << "\n";
    }
    std::cout << "  扩容失败后 size=" << v.size() << " capacity=" << v.capacity()
              << "（强保证：容器内容未被破坏）\n";
}

// ---------------------------------------------------------------------------
// 主函数：按演示顺序组织
// ---------------------------------------------------------------------------
int main() {
    std::cout << "========== 演示 1：std::exception 继承体系 ==========\n";
    catchByBase();
    std::cout << "\n";

    std::cout << "========== 演示 2：noexcept ==========\n";
    std::cout << std::boolalpha;  // 让 bool 打印 true/false 而不是 1/0
    // noexcept(表达式) 是编译期运算符：问"这个调用会不会抛异常"
    std::cout << "  noexcept(noThrowFunc())  = " << noexcept(noThrowFunc()) << "\n";
    std::cout << "  noexcept(mayThrowFunc()) = " << noexcept(mayThrowFunc()) << "\n";
    // 析构函数默认 noexcept(true)，即使手写也没写：析构抛异常会 terminate，标准干脆默认"不抛"
    std::cout << "  手写空析构 noexcept = "
              << noexcept(std::declval<DefaultDtor&>().~DefaultDtor()) << "\n";
    // 标准库容器移动构造是 noexcept 的：vector 扩容才敢用"移动"搬元素（若移动可能抛就退化为拷贝）
    std::cout << "  std::vector<int> 移动构造 noexcept = "
              << noexcept(std::vector<int>(std::declval<std::vector<int>>())) << "\n";
    std::cout << "  std::string 移动构造   noexcept = "
              << noexcept(std::string(std::declval<std::string>())) << "\n";
    // 说明（不执行）：void bad() noexcept { throw ...; } 违规抛异常 → std::terminate() 进程直接死
    std::cout << "  （注意：noexcept 函数若真抛异常 → std::terminate()，不进任何 catch）\n";
    try {  // 非 noexcept 函数：可以正常被 try/catch 处理
        mayThrowFunc();
    } catch (const std::runtime_error& e) {
        std::cout << "  [捕获] " << e.what() << "\n";
    }
    std::cout << "\n";

    std::cout << "========== 演示 3：异常安全级别（实测强保证）==========\n";
    strongGuaranteeDemo();
    std::cout << "\n";

    std::cout << "========== 演示 4：RAII 与异常安全 ==========\n";
    std::cout << "  --- unique_ptr 自动释放 ---\n";
    try {
        raiiSmartPointerDemo();
    } catch (const std::runtime_error& e) {
        std::cout << "  [捕获] " << e.what() << "（buf 已在栈展开时自动 delete[]）\n";
    }
    std::cout << "  --- lock_guard 自动解锁 ---\n";
    try {
        raiiLockDemo();
    } catch (const std::runtime_error& e) {
        std::cout << "  [捕获] " << e.what() << "（guard 已自动 unlock，不会死锁）\n";
    }
    std::cout << "\n";

    std::cout << "========== 演示 5：真实场景 —— vector 扩容失败抛 bad_alloc ==========\n";
    vectorGrowthDemo();

    return 0;  // 所有异常都被捕获，正常退出
}

// ============================================================================
// 运行结果与解析（真实编译运行输出，非手写）
// 编译：g++ -std=c++17 -Wall -Wextra -pedantic 02_标准异常与异常安全.cpp -o /tmp/02_标准异常与异常安全.bin
// 运行：/tmp/02_标准异常与异常安全.bin     （退出码 0，所有异常均被捕获）
// ========== 演示 1：std::exception 继承体系 ==========
//     runtime_error → what() = "打开数据库超时（运行时错误）"
//     out_of_range → what() = "vector::at 下标越界（逻辑错误）"
//     logic_error  → what() = "状态机进入非法状态（逻辑错误）"
//
// 逐行解析：
//   * 三个不同的具体异常全部被同一个 catch(const std::exception&) 接住，
//     且 what() 各自打印出自己构造时的信息 —— 这就是虚函数多态在异常
//     体系中的应用：按基类引用捕获，调用时派发到真实类型。
//   * 工程意义：写一个 catch(const std::exception&) 就能兜住所有标准异常；
//     自定义异常只要继承 std::exception 也能被它接住（见 01 例程演示 3）。
//   * 注意 hierarchy：out_of_range 属于 logic_error（程序逻辑 bug 类，
//     理论上可修复）；runtime_error 表示环境/输入导致的运行期错误 ——
//     选择抛哪个类本身就在向调用方传达错误性质。
//
// ========== 演示 2：noexcept ==========
//   noexcept(noThrowFunc())  = true
//   noexcept(mayThrowFunc()) = false
//   手写空析构 noexcept = true
//   std::vector<int> 移动构造 noexcept = true
//   std::string 移动构造   noexcept = true
//   （注意：noexcept 函数若真抛异常 → std::terminate()，不进任何 catch）
//   mayThrowFunc()：没写 noexcept，可能抛异常
//   [捕获] mayThrowFunc 抛出的异常
//
// 逐行解析：
//   * noexcept(表达式) 是编译期运算符：true/false 在编译时就能确定。
//   * 第 3 行：析构函数即使手写、没写 noexcept，也是 true —— 标准规定
//     析构函数默认 noexcept(true)（因为析构抛异常会直接 terminate，
//     标准干脆禁止这个可能）。教训：绝不要在析构函数里抛异常。
//   * 第 4、5 行：std::vector/std::string 的移动构造都是 noexcept ——
//     这正是 vector 扩容时敢用"移动"搬运元素的前提（移动不抛才安全；
//     若移动可能抛，扩容会退化为拷贝，性能变差）。
//   * 最后两行：非 noexcept 的 mayThrowFunc 抛出的异常能被正常捕获；
//     而 noexcept 函数一旦违规抛异常，不会进任何 catch，而是 std::terminate()
//     直接终止进程（本程序故意不演示，因为演示 = 进程死亡）。
//
// ========== 演示 3：异常安全级别（实测强保证）==========
//   push_back 前 v.size() = 2
//   [捕获] Flaky 拷贝失败（模拟中途出错）
//   push_back 失败后 v.size() = 2（强保证：失败 = 好像没发生过）
//
// 逐行解析：
//   * Flaky 的拷贝构造故意抛异常，模拟"拷贝元素途中内存不足"这类不可控
//     错误；push_back 在把元素拷进容器时触发了它。
//   * 关键现象：异常后 v.size() 仍是 2，与失败前完全一致 —— 标准库对
//     单元素 push_back 承诺"强异常安全保证"：要么成功，要么容器原封不动，
//     绝不留"半成品"状态。这是生产代码依赖的核心保证（例如事务性写入）。
//   * 对比"基本保证"：若只保证"对象仍有效但状态可能变了"（如某些自写
//     数据结构），调用方就得多写回滚逻辑 —— 这就是三个级别的现实差异。
//
// ========== 演示 4：RAII 与异常安全 ==========
//   --- unique_ptr 自动释放 ---
//   [捕获] RAII 函数中途出错（buf 已在栈展开时自动 delete[]）
//   --- lock_guard 自动解锁 ---
//   已持锁进入临界区
//   [捕获] 临界区内抛异常（guard 已自动 unlock，不会死锁）
//
// 逐行解析：
//   * unique_ptr：raiiSmartPointerDemo 在持有 256 KiB 堆内存（65536 × 4
//     字节）时抛异常，函数栈展开触发 buf 析构 → 自动 delete[]。换成裸
//     new + 手动 delete 的写法，异常路径上漏一个 delete 就是一次泄漏。
//   * lock_guard：临界区内抛异常，栈展开触发 guard 析构 → 自动 unlock。
//     若手动 lock/unlock，持锁抛异常 = 锁永远不释放 = 其他线程死锁。
//   * 两者本质相同：把"释放"绑定到局部对象的析构函数上（RAII），
//     异常发生时由栈展开机制代为执行 —— 业务代码里不需要任何 try/catch。
//
// ========== 演示 5：真实场景 —— vector 扩容失败抛 bad_alloc ==========
//   扩容前 size=16 capacity=16
//   [捕获 std::bad_alloc] std::bad_alloc
//   扩容失败后 size=16 capacity=16（强保证：容器内容未被破坏）
//
// 逐行解析：
//   * resize(2^63-1) 触发扩容：需要重新分配约 2^63-1 字节的新缓冲区，
//     operator new 直接拒绝（远超 x86-64 可寻址范围）→ 抛 std::bad_alloc，
//     what() 内容就是 "std::bad_alloc"。
//   * 失败后 size 与 capacity 都保持 16 —— 扩容失败不影响原容器内容，
//     又一次实测"强保证"（分配失败时容器不变）。
//   * 运维真相（注释里已写）：Linux 默认 overcommit 下，物理内存真正耗尽
//     时进程往往先被 OOM killer 杀死，而不是优雅地抛 bad_alloc；bad_alloc
//     更常见于"单次请求量级离谱"（如本例）或 32 位地址空间耗尽。
//     所以生产代码既要捕获 bad_alloc，也要监控内存水位。
