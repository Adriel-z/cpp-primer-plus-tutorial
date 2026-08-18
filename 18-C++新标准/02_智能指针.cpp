/*
 * ============================================================
 * 02_智能指针.cpp —— 内存管理的现代形态：unique_ptr / shared_ptr / weak_ptr
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 18 章《探讨 C++ 新标准》—— 智能指针
 *              （前置：第 12 章"类和动态内存分配"——那里我们还在手工 new/delete）
 * 学习目标：
 *   1. unique_ptr：独占所有权，不可拷贝、可移动；自定义删除器 = RAII 的现代形态
 *   2. shared_ptr：引用计数、use_count；对象 16 字节 vs unique_ptr 8 字节的真实大小
 *   3. weak_ptr：打破循环引用（实测两个对象互相 shared_ptr 导致泄漏，用 weak_ptr 修复）
 *   4. make_unique / make_shared：异常安全 + 单次分配
 *   5. 真实场景：工厂函数返回 unique_ptr；观察者模式用 weak_ptr
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 02_智能指针.cpp -o /tmp/a02
 *   /tmp/a02
 * ============================================================
 */
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <cstdio>      // std::fopen / std::fclose（自定义删除器演示）
#include <chrono>      // 性能实测
#include <stdexcept>   // std::runtime_error（异常安全演示）
#include <utility>     // std::swap / std::move

// ---------- 文件作用域的辅助类型（局部类不能有静态成员，故放这里） ----------

// 演示"构造/析构可观察"的玩具类：打印谁被创建、谁被销毁
struct Gadget {
    int id;
    explicit Gadget(int i) : id(i) { std::cout << "    Gadget(" << id << ") 构造\n"; }
    ~Gadget() { std::cout << "    ~Gadget(" << id << ") 析构\n"; }
};

// 用于"异常安全"演示的计数类：alive 统计当前存活对象数
namespace {
int alive_count = 0;   // 匿名命名空间：本文件内可见的全局计数器
}
struct Counted {
    Counted() { ++alive_count; }
    ~Counted() { --alive_count; }
};

// 演示"异常安全"用的两个函数：sink 接收 shared_ptr，boom 负责抛异常
void sink(std::shared_ptr<Counted> p, int x) {
    (void)p; (void)x;                    // 形参暂不使用，消除 -Wextra 未使用警告
}
void boom() { throw std::runtime_error("boom"); }

// 自定义删除器：包一层普通函数。直接用 decltype(&std::fclose) 会让 glibc 的
// __THROW 属性泄漏进 unique_ptr 模板参数，触发 -Wignored-attributes 警告；
// 自己写的普通函数没有这些属性，编译零警告。
void closeFile(std::FILE* f) { std::fclose(f); }

// ---------- 观察者模式（真实场景）的接口与实现 ----------
// 观察者接口：所有观察者实现 update() 接收价格变化
struct Observer {
    virtual ~Observer() = default;       // 多态基类必须有虚析构（第 13 章知识）
    virtual void update(int price) = 0;  // 纯虚函数：价格更新回调
};
// 具体观察者：投资者 —— 名字 + 记录看到的价格
struct Investor : Observer {
    std::string name;
    explicit Investor(std::string n) : name(std::move(n)) {}
    void update(int price) override {
        std::cout << "    [投资者 " << name << "] 收到价格更新：" << price << '\n';
    }
};
// 主题：股票 —— 持有观察者列表；用 weak_ptr 存储（关键设计！）
struct Stock {
    std::vector<std::weak_ptr<Observer>> watchers;   // 弱引用列表：不增加观察者计数
    void attach(const std::shared_ptr<Observer>& o) { watchers.push_back(o); }
    void notify(int price) {
        for (auto& w : watchers) {
            if (auto sp = w.lock()) {    // lock()：临时提升为 shared_ptr 才能访问
                sp->update(price);       // lock() 成功 → 观察者还活着，通知它
            }                            // lock() 失败 → 观察者已销毁，静默跳过
        }
    }
};

int main() {
    std::cout << "========== 1. unique_ptr：独占所有权 ==========\n";
    {
        // 工厂函数返回 unique_ptr：所有权从函数"转移"给调用者，清晰无歧义
        auto g = std::make_unique<Gadget>(1);
        std::cout << "    g->id = " << g->id << "（-> 用法与裸指针完全一样）\n";
        std::cout << "    g.get() = " << g.get() << "（取出裸指针仅供观察，绝不手动 delete）\n";
        // 不可拷贝：独占所有权意味着"复制一份"没有意义 —— 拷贝构造被删除
        // auto g2 = g;   // 编译错误！g++ 15.2 实测：
        //                 // error: use of deleted function
        //                 // 'std::unique_ptr<_Tp, _Dp>::unique_ptr(const std::unique_ptr<_Tp, _Dp>&)'
        auto g2 = std::move(g);          // 但可以移动：所有权从 g 转移到 g2，g 自动置空
        std::cout << "    std::move(g) 后 g 为空？" << (g == nullptr)
                  << "；g2->id = " << g2->id << '\n';
    }   // 离开作用域：g2 析构 → 自动 delete 内部 Gadget —— 无需手写 delete
    std::cout << "    离开作用域后 Gadget 已自动释放（RAII：资源生命周期 = 对象生命周期）\n";

    std::cout << "\n========== 2. 自定义删除器：用 RAII 管理 C 资源 ==========\n";
    {
        // 第二个模板参数是删除器类型；这里用自定义函数 closeFile（见文件头）
        std::unique_ptr<std::FILE, decltype(&closeFile)> fp(
            std::fopen("/tmp/raii_demo.txt", "w"), closeFile);
        if (fp) {                        // unique_ptr 可隐式转 bool：判空很方便
            std::fputs("hello RAII", fp.get());   // fp.get() 取出 FILE* 给 C 函数用
            std::cout << "    已写入文件；fp 析构时自动 fclose —— "
                         "即使中途 return 或抛异常也不会漏关（RAII 最大价值）\n";
        } else {
            std::cout << "    fopen 失败（/tmp 不可写？）\n";
        }
    }

    std::cout << "\n========== 3. shared_ptr：引用计数 ==========\n";
    auto s1 = std::make_shared<int>(42);
    std::cout << "    make_shared 后 use_count = " << s1.use_count() << '\n';  // 1
    auto s2 = s1;                        // 拷贝：引用计数 +1
    auto s3 = s1;                        // 再拷贝：+1
    std::cout << "    拷贝两次后 use_count = " << s1.use_count() << '\n';      // 3
    s2.reset();                          // 放弃一个引用：计数 -1（reset = 置空）
    std::cout << "    s2.reset() 后 use_count = " << s1.use_count() << '\n';   // 2

    // 对象大小实测（x86-64 / libstdc++）：
    // unique_ptr 只包 1 个裸指针 = 8 字节；
    // shared_ptr 要同时持有"对象指针 + 控制块指针"两个指针 = 16 字节
    std::cout << "    sizeof(unique_ptr<int>) = " << sizeof(std::unique_ptr<int>) << " 字节\n";
    std::cout << "    sizeof(shared_ptr<int>) = " << sizeof(std::shared_ptr<int>) << " 字节\n";
    // 控制块开销的真相：每个 shared_ptr 管理的对象都附带一个"控制块"，
    // 至少包含强引用计数 + 弱引用计数（libstdc++ 各 4 字节原子字）+ 虚表指针（8 字节），
    // 合计 ≥ 16 字节 —— 这就是常说的"shared_ptr 有 16 字节左右控制块开销"的来源；
    // make_shared 会把对象也内联进控制块，只做一次堆分配。
    std::cout << "    控制块 = 强/弱两个原子计数 + 虚表指针，约 16 字节起 —— "
                 "shared_ptr 比裸指针贵在'计数 + 控制块'，这是真实的内存开销\n";

    // 拷贝 vs 移动性能实测：拷贝要原子地 ++ / -- 引用计数（原子操作带总线锁开销）；
    // 而"纯移动"（std::swap 内部就是三次指针交换，与移动同代价）完全不碰计数。
    // 注意：默认 -O0 下函数调用开销占了大头，真实差距比测出来的更大。
    constexpr long N = 50'000'000;       // 5000 万次
    auto sp = std::make_shared<int>(7);
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < N; ++i) {
        auto tmp = sp;                   // 拷贝：计数 ++ 然后 --（两次原子操作）
        (void)tmp;
    }
    auto t1 = std::chrono::steady_clock::now();
    auto sp2 = std::make_shared<int>(7);
    auto sp3 = std::make_shared<int>(8);
    for (long i = 0; i < N; ++i) {
        std::swap(sp2, sp3);             // 交换：纯指针搬运，零原子操作（移动同代价）
    }
    auto t2 = std::chrono::steady_clock::now();
    long copy_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    long swap_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
    std::cout << "    拷贝 " << N << " 次耗时 " << copy_ms << " ms\n";
    std::cout << "    纯移动 " << N << " 次耗时 " << swap_ms << " ms\n";
    if (swap_ms > 0) {
        std::cout << "    拷贝比纯移动慢约 " << copy_ms / swap_ms
                  << " 倍（-O0 下差距已明显；开 -O2 后原子计数 vs 指针搬运的差距会更大 —— "
                     "所以传参/返回 shared_ptr 时优先移动，不要复制）\n";
    }

    std::cout << "\n========== 4. 循环引用：shared_ptr 的经典内存泄漏 ==========\n";
    // Node：双向链表节点 —— 两个节点互相持有对方的 shared_ptr
    struct Node {
        std::shared_ptr<Node> next;      // 强引用：指向下一个节点（拥有它）
        int id;
        explicit Node(int i) : id(i) {}
        ~Node() { std::cout << "    ~Node(" << id << ") 被调用\n"; }
    };
    {
        auto a = std::make_shared<Node>(1);
        auto b = std::make_shared<Node>(2);
        a->next = b;                     // a 持有 b：b 的计数 1→2
        b->next = a;                     // b 持有 a：a 的计数 1→2 —— 环形成了！
    }   // 离开作用域：局部 a、b 释放，各自计数 2→1，永远到不了 0 → 都不析构
    std::cout << "    注意！上面没有任何 ~Node 输出 —— 两个节点互相引用，"
                 "谁都无法释放（内存泄漏！）\n";

    // 修复：把"子→父"的反向指针改成 weak_ptr（只观察、不计数）
    struct SafeNode {
        std::shared_ptr<SafeNode> next;  // 父→子：强引用（真正拥有）
        std::weak_ptr<SafeNode> back;    // 子→父：弱引用（不增加计数）
        int id;
        explicit SafeNode(int i) : id(i) {}
        ~SafeNode() { std::cout << "    ~SafeNode(" << id << ") 被调用\n"; }
    };
    {
        auto a = std::make_shared<SafeNode>(1);
        auto b = std::make_shared<SafeNode>(2);
        a->next = b;
        b->back = a;                     // 弱引用：不增加 a 的强计数
        std::cout << "    b->back.use_count() = " << b->back.use_count()
                  << "（弱引用不影响强计数，a 的强计数仍是 1）\n";
        if (auto sp = b->back.lock()) {  // 要访问弱引用的对象，必须先 lock() 提升
            std::cout << "    b->back.lock() 成功 → a->id = " << sp->id << '\n';
        }
    }   // 离开作用域：a、b 强计数归零 → 双双正常析构
    std::cout << "    上面两个 ~SafeNode 都执行了 —— 循环引用被 weak_ptr 打破\n";

    std::cout << "\n========== 5. make_shared 的异常安全 ==========\n";
    try {
        // 危险写法：shared_ptr<Counted>(new Counted) 中 new 出来的裸指针要等 shared_ptr
        // 构造完成后才有人接管。若求值顺序是"先 new、后 boom() 抛异常"，新分配的对象
        // 无人接管 → 泄漏（C++ 标准不保证参数求值顺序，绝不能赌）
        sink(std::shared_ptr<Counted>(new Counted), (boom(), 0));
    } catch (const std::exception&) {
        std::cout << "    捕获异常后 alive = " << alive_count
                  << "（本机 g++ 从右往左求值，boom() 先抛、new 没执行；"
                     "但换个编译器/换台机器可能先 new —— 危险写法永远不要用）\n";
    }
    try {
        // 正确写法：make_shared 一步到位构造好 shared_ptr 临时对象，
        // 即使 boom() 抛异常，临时对象析构时自动释放 —— 不可能泄漏
        sink(std::make_shared<Counted>(), (boom(), 0));
    } catch (const std::exception&) {
        std::cout << "    make_shared 写法：alive = " << alive_count
                  << "（无论求值顺序如何都是 0 —— 异常安全）\n";
    }

    std::cout << "\n========== 6. 真实场景：观察者模式（weak_ptr 防悬挂） ==========\n";
    auto stock = std::make_shared<Stock>();
    auto alice = std::make_shared<Investor>("Alice");
    auto bob = std::make_shared<Investor>("Bob");
    stock->attach(alice);
    stock->attach(bob);
    std::cout << "    第一次通知（两个观察者都在）：\n";
    stock->notify(100);
    alice.reset();                        // Alice 销毁（模拟观察者注销/退出）
    std::cout << "    alice.reset() 销毁后，第二次通知：\n";
    stock->notify(101);                   // 只有 Bob 收到 —— weak_ptr 自动跳过已销毁者

    std::cout << "\n程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 02_智能指针.cpp -o /tmp/a02
   编译状态：零警告通过。
   运行输出（本机实测：g++ 15.2 / Ubuntu 26.04 / x86-64；地址与耗时每次运行略有不同）：
   ========== 1. unique_ptr：独占所有权 ==========
       Gadget(1) 构造
       g->id = 1（-> 用法与裸指针完全一样）
       g.get() = 0x60cc53134030（取出裸指针仅供观察，绝不手动 delete）
       std::move(g) 后 g 为空？1；g2->id = 1
       ~Gadget(1) 析构
       离开作用域后 Gadget 已自动释放（RAII：资源生命周期 = 对象生命周期）

   ========== 2. 自定义删除器：用 RAII 管理 C 资源 ==========
       已写入文件；fp 析构时自动 fclose —— 即使中途 return 或抛异常也不会漏关（RAII 最大价值）

   ========== 3. shared_ptr：引用计数 ==========
       make_shared 后 use_count = 1
       拷贝两次后 use_count = 3
       s2.reset() 后 use_count = 2
       sizeof(unique_ptr<int>) = 8 字节
       sizeof(shared_ptr<int>) = 16 字节
       控制块 = 强/弱两个原子计数 + 虚表指针，约 16 字节起 —— shared_ptr 比裸指针贵在'计数 + 控制块'，这是真实的内存开销
       拷贝 50000000 次耗时 1719 ms
       纯移动 50000000 次耗时 800 ms
       拷贝比纯移动慢约 2 倍（-O0 下差距已明显；开 -O2 后原子计数 vs 指针搬运的差距会更大 —— 所以传参/返回 shared_ptr 时优先移动，不要复制）

   ========== 4. 循环引用：shared_ptr 的经典内存泄漏 ==========
       注意！上面没有任何 ~Node 输出 —— 两个节点互相引用，谁都无法释放（内存泄漏！）
       b->back.use_count() = 1（弱引用不影响强计数，a 的强计数仍是 1）
       b->back.lock() 成功 → a->id = 1
       ~SafeNode(1) 被调用
       ~SafeNode(2) 被调用
       上面两个 ~SafeNode 都执行了 —— 循环引用被 weak_ptr 打破

   ========== 5. make_shared 的异常安全 ==========
       捕获异常后 alive = 0（本机 g++ 从右往左求值，boom() 先抛、new 没执行；但换个编译器/换台机器可能先 new —— 危险写法永远不要用）
       make_shared 写法：alive = 0（无论求值顺序如何都是 0 —— 异常安全）

   ========== 6. 真实场景：观察者模式（weak_ptr 防悬挂） ==========
       第一次通知（两个观察者都在）：
       [投资者 Alice] 收到价格更新：100
       [投资者 Bob] 收到价格更新：100
       alice.reset() 销毁后，第二次通知：
       [投资者 Bob] 收到价格更新：101

   程序正常结束。

   逐行解析（结合知识点）：
   - "Gadget(1) 构造 / ~Gadget(1) 析构"：构造发生在 make_shared 时；析构发生在离开
     作用域时（g2 销毁）——整个过程没有一行手写 delete，这就是 RAII：
     "资源获取即初始化，对象销毁即资源释放"。
   - "std::move(g) 后 g 为空？1"：unique_ptr 移动后源对象被置空（输出 1 = true），
     保证同一块内存永远只有一个 owner —— 独占所有权语义。
   - 自定义删除器小节：fopen/fclose 是 C 库资源，普通代码忘了 fclose 就泄漏文件描述符；
     unique_ptr 自定义删除器把"关闭"绑定进析构，中途 return / 抛异常也不会漏 ——
     RAII 的工程价值所在。
   - "use_count：1 → 3 → 2"：一次拷贝 +1，reset 一次 -1 —— 引用计数的实时账本；
     计数归零才真正 delete 对象。
   - "sizeof(unique_ptr<int>) = 8 / sizeof(shared_ptr<int>) = 16"：x86-64 上指针 8 字节；
     shared_ptr 是两个指针（对象指针 + 控制块指针）所以是 16 —— 这是可测量的真实开销。
   - "拷贝 50000000 次 1719 ms vs 纯移动 800 ms"：拷贝每次要做两次原子计数操作
     （++ 和 --），原子操作在硬件层要锁总线/缓存行；std::swap 内部只是三次指针交换，
     零原子操作。实测慢约 2 倍（-O0）；开优化后差距更大。工程结论：
     传 shared_ptr 参数、放进容器时，能移动就别拷贝。
   - "注意！上面没有任何 ~Node 输出"：两个 Node 互相持有 shared_ptr，强计数互相撑着
     永不归零 → 内存泄漏。这是 shared_ptr 最经典的坑：**循环引用**。
   - "b->back.use_count() = 1"：weak_ptr 不增加强计数（输出 1 说明 a 只被局部变量持有）。
   - "~SafeNode(1) / ~SafeNode(2) 都执行了"：把反向指针改成 weak_ptr 后计数正常归零，
     循环引用被打破 —— 工程铁律：父→子用 shared_ptr，子→父用 weak_ptr。
   - "捕获异常后 alive = 0"：本机 g++ 参数从右往左求值，boom() 先抛、new 没执行，
     所以这次没泄漏；但标准不保证求值顺序，另一个编译器上可能先 new 再抛 → 泄漏。
     make_shared 写法无论顺序如何 alive 恒为 0 —— 这就是"用 make_shared 替代
     new + shared_ptr 构造"的异常安全理由（Effective Modern C++ Item 21）。
   - 观察者模式：Alice 销毁后第二次通知只剩 Bob —— weak_ptr 列表里的失效项被 lock()
     自动识别并跳过，观察者不会变成"悬垂指针"被误调。 */