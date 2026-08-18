/*
 * ============================================================
 * 04_移动语义与并发.cpp —— 性能之源：移动语义 + 线程与并发入门
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 18 章《探讨 C++ 新标准》
 *              —— 移动语义与并发（全书"现代化收尾"的最后两座山）
 * 学习目标：
 *   1. 右值引用 &&：只能绑定"临时值"的引用类型
 *   2. std::move 的真实语义：只是"类型转换"，不搬任何东西（打印状态验证）
 *   3. 移动构造/移动赋值实战：大字符串移动 vs 拷贝实测（移动几乎零成本）
 *   4. std::thread：创建线程、join / detach、线程函数传参
 *   5. std::mutex + lock_guard：数据竞争演示（两线程 ++ 同一变量出错，
 *      加锁后正确 —— 真实输出对比）
 *   6. std::atomic 简介（无锁的原子变量）
 *   7. 真实数据：std::thread::hardware_concurrency() 打印本机实际核心数
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 04_移动语义与并发.cpp -o /tmp/a04
 *   /tmp/a04
 * ============================================================
 */
#include <iostream>
#include <string>
#include <thread>     // std::thread / std::this_thread
#include <mutex>      // std::mutex / std::lock_guard
#include <atomic>     // std::atomic
#include <chrono>     // 计时

int main() {
    std::cout << "========== 1. 右值引用 &&：绑定临时值 ==========\n";
    int x = 5;
    int& lref = x;                        // 左值引用：绑定"有名字、能取地址"的左值
    std::cout << "int& lref = x; lref = " << lref << "（左值引用是 x 的别名）\n";
    // int& bad = 5;                      // 编译错误：5 是临时值（右值），左值引用绑不上
    int&& rref = 5;                       // 右值引用：专门绑定临时值（右值）
    std::cout << "int&& rref = 5; rref = " << rref << '\n';
    rref = 99;                            // 右值引用变量本身是左值，可以修改
    std::cout << "修改 rref 后 = " << rref << '\n';
    // 函数重载能区分"传左值"还是"传右值"，这正是移动操作得以实现的语言基础

    std::cout << "\n========== 2. std::move 的真相：只是转换，不搬东西 ==========\n";
    std::string s = "hello, world";
    std::cout << "移动前 s = \"" << s << "\"，长度 " << s.size() << '\n';
    std::string&& r = std::move(s);       // std::move 只做一件事：把 s 转成右值引用
    (void)r;                              // r 只是 s 的别名；这行证明"转换本身无副作用"
    std::cout << "std::move(s) 之后（还没真正移动），s = \"" << s
              << "\"，长度 " << s.size() << " —— 内容原封不动！\n";
    std::string t = std::move(s);         // 真正移动发生在这里：t 的移动构造拿走 s 的缓冲区
    std::cout << "移动构造后 t = \"" << t << "\"，长度 " << t.size() << '\n';
    std::cout << "移动后 s 长度 = " << s.size()
              << "（被移走的对象处于\"有效但未指定\"状态，通常为空）\n";
    std::cout << "结论：std::move 本身不搬数据，它只是\"放行\"移动操作；"
                 "搬数据的是移动构造函数。\n";

    std::cout << "\n========== 3. 移动构造/移动赋值实战 + 性能实测 ==========\n";
    // 自定义资源类：模拟"持有堆内存"的类型（std::string / std::vector 的底层就是它）
    // 完整实现"三五大法则"：析构 + 拷贝构造/赋值 + 移动构造/赋值
    struct CharBuffer {
        char* data = nullptr;             // 指向堆上缓冲区
        size_t size = 0;
        // 注意初始化列表顺序必须与成员声明顺序一致（先 data 后 size），
        // 否则 -Wreorder 警告：成员总是按"声明顺序"初始化，与列表书写顺序无关
        explicit CharBuffer(size_t n) : data(new char[n]), size(n) {
            for (size_t i = 0; i < n; ++i) data[i] = 'a' + (i % 26);  // 填充内容
        }
        ~CharBuffer() { delete[] data; }  // 释放堆内存；delete[] nullptr 是安全的

        // 拷贝构造：深拷贝 —— 新开一块内存，逐字节复制（昂贵，O(n)）
        CharBuffer(const CharBuffer& other)
            : data(new char[other.size]), size(other.size) {
            for (size_t i = 0; i < size; ++i) data[i] = other.data[i];
        }
        // 拷贝赋值：先释放自己的旧资源，再深拷贝（自赋值检查）
        CharBuffer& operator=(const CharBuffer& other) {
            if (this != &other) {
                delete[] data;
                size = other.size;
                data = new char[size];
                for (size_t i = 0; i < size; ++i) data[i] = other.data[i];
            }
            return *this;
        }
        // 移动构造：O(1)！直接偷走对方的指针，再把对方置空（防止双重释放）
        CharBuffer(CharBuffer&& other) noexcept
            : data(other.data), size(other.size) {
            other.data = nullptr;
            other.size = 0;
        }
        // 移动赋值：先释放自己旧的资源，再偷走对方的
        CharBuffer& operator=(CharBuffer&& other) noexcept {
            if (this != &other) {
                delete[] data;           // 释放自己的旧资源（这里就是 1 字节的小缓冲区）
                data = other.data;       // 偷指针
                size = other.size;
                other.data = nullptr;    // 源对象置空
                other.size = 0;
            }
            return *this;
        }
    };

    constexpr size_t BIG = 50'000'000;    // 5000 万个字符 ≈ 50MB
    std::cout << "    创建 " << BIG / 1'000'000 << " MB 的 CharBuffer……\n";
    CharBuffer big(BIG);
    auto tt0 = std::chrono::steady_clock::now();
    CharBuffer copy = big;                // 拷贝构造：深拷贝 50MB
    auto tt1 = std::chrono::steady_clock::now();
    CharBuffer moved = std::move(big);    // 移动构造：偷指针，O(1)
    auto tt2 = std::chrono::steady_clock::now();
    long copy_us = std::chrono::duration_cast<std::chrono::microseconds>(tt1 - tt0).count();
    long move_us = std::chrono::duration_cast<std::chrono::microseconds>(tt2 - tt1).count();
    std::cout << "    拷贝构造耗时 " << copy_us << " 微秒（把 50MB 逐字节复制一遍）\n";
    if (move_us == 0) {
        std::cout << "    移动构造耗时不足 1 微秒（几乎零成本）\n";
    } else {
        std::cout << "    移动构造耗时 " << move_us << " 微秒（只交换了两个指针）\n";
        std::cout << "    移动比拷贝快约 " << copy_us / move_us << " 倍\n";
    }
    std::cout << "    被移动后的 big.size = " << big.size
              << "（资源已归 moved 所有）\n";
    // 移动赋值实战：target 先持有 1 字节资源，被赋值为 moved 的 50MB
    CharBuffer target(1);
    target = std::move(moved);            // 移动赋值：释放旧的 1 字节，偷走 50MB
    std::cout << "    移动赋值后 target.size = " << target.size
              << "，moved.size = " << moved.size << "（旧资源已被释放，新资源被接管）\n";

    std::cout << "\n========== 4. std::thread：创建 / join / detach ==========\n";
    // 真实数据：现代 CPU 都是多核的。hardware_concurrency() 返回"硬件支持的并发线程数"
    //（x86 上通常是逻辑核数 = 物理核数 × 超线程数）
    unsigned cores = std::thread::hardware_concurrency();
    std::cout << "    本机 std::thread::hardware_concurrency() = " << cores << " 个逻辑核\n";

    // 线程函数：lambda，接收 (id, job) 两个参数
    auto worker = [](int id, const std::string& job) {
        std::cout << "    线程 " << id << " 开始执行：" << job << '\n';
    };
    std::thread t1(worker, 1, "任务A");   // 创建线程：把"函数 + 参数"传进去，线程立即启动
    t1.join();                            // join：主线程阻塞等待 t1 跑完（必须 join 或 detach）
    std::cout << "    t1.join() 返回，说明线程 1 已结束\n";

    // 传参按值拷贝；lambda 捕获引用时，引用语义照常生效
    int holder = 0;
    auto refWorker = [&holder](int v) { holder += v; };
    std::thread t2(refWorker, 10);        // 线程里执行 holder += 10
    t2.join();
    std::cout << "    线程内修改 holder 后 = " << holder << '\n';

    // detach：分离 —— 主线程不等待，线程在后台自己跑完
    std::thread t3([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::cout << "    分离线程完成（主线程没有等它）\n";
    });
    t3.detach();                          // 分离后不能再 join
    std::this_thread::sleep_for(std::chrono::milliseconds(100));  // 给分离线程时间跑完
    std::cout << "    detach 演示结束（注意：分离线程若访问已销毁的栈变量是未定义行为，工程中慎用）\n";

    std::cout << "\n========== 5. 数据竞争：两线程 ++ 同一变量 ==========\n";
    constexpr int ITER = 1'000'000;       // 每个线程各加 100 万次
    std::cout << "    理论正确结果：" << 2 * ITER << '\n';

    // 错误示范：不加锁。counter++ 在机器层面是"读-改-写"三步，
    // 两个线程交错执行时，后写会覆盖先写 → 丢更新 → 结果小于 200 万
    int counter = 0;
    std::thread racer1([&] { for (int i = 0; i < ITER; ++i) ++counter; });
    std::thread racer2([&] { for (int i = 0; i < ITER; ++i) ++counter; });
    racer1.join();
    racer2.join();
    std::cout << "    无锁 ++ 后 counter = " << counter
              << "（≠ 2000000 → 数据竞争！丢了 " << 2 * ITER - counter << " 次更新）\n";

    // 正确示范 1：std::mutex + lock_guard（RAII 锁：进作用域加锁，出作用域自动解锁）
    int safe_counter = 0;
    std::mutex mtx;                       // 互斥锁：同一时刻只允许一个线程进入临界区
    std::thread locked1([&] {
        for (int i = 0; i < ITER; ++i) {
            std::lock_guard<std::mutex> lock(mtx);  // 构造 = 加锁
            ++safe_counter;                        // 临界区：互斥保护
        }                                          // 析构 = 解锁（即使抛异常也解锁）
    });
    std::thread locked2([&] {
        for (int i = 0; i < ITER; ++i) {
            std::lock_guard<std::mutex> lock(mtx);
            ++safe_counter;
        }
    });
    locked1.join();
    locked2.join();
    std::cout << "    mutex 加锁后 safe_counter = " << safe_counter << "（正确！）\n";

    // 正确示范 2：std::atomic 原子变量 —— 硬件保证 ++ 不可分割，无锁更轻量
    std::atomic<int> atomic_counter{0};
    std::thread atomic1([&] { for (int i = 0; i < ITER; ++i) ++atomic_counter; });
    std::thread atomic2([&] { for (int i = 0; i < ITER; ++i) ++atomic_counter; });
    atomic1.join();
    atomic2.join();
    std::cout << "    std::atomic 后 atomic_counter = " << atomic_counter << "（正确！）\n";

    std::cout << "\n========== 总结 ==========\n";
    std::cout << "    移动语义让\"传大对象\"从\"深拷贝\"变成\"指针转移\"（性能数量级提升）；\n";
    std::cout << "    并发三件套：std::thread（线程）、std::mutex（互斥锁）、std::atomic（原子变量）；\n";
    std::cout << "    工程建议：能共享就共享读，必须写就加锁；计数类操作用 atomic 更轻。\n";
    std::cout << "程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 04_移动语义与并发.cpp -o /tmp/a04
   编译状态：零警告通过。
   运行输出（本机实测：g++ 15.2 / Ubuntu 26.04 / x86-64，8 逻辑核；
   拷贝耗时与"无锁 counter"的数值每次运行都不同，其余输出确定。
   本机连跑三次，"无锁 counter"分别是 1059214 / 1277428 / 1057222，每次都错）：
   ========== 1. 右值引用 &&：绑定临时值 ==========
   int& lref = x; lref = 5（左值引用是 x 的别名）
   int&& rref = 5; rref = 5
   修改 rref 后 = 99

   ========== 2. std::move 的真相：只是转换，不搬东西 ==========
   移动前 s = "hello, world"，长度 12
   std::move(s) 之后（还没真正移动），s = "hello, world"，长度 12 —— 内容原封不动！
   移动构造后 t = "hello, world"，长度 12
   移动后 s 长度 = 0（被移走的对象处于"有效但未指定"状态，通常为空）
   结论：std::move 本身不搬数据，它只是"放行"移动操作；搬数据的是移动构造函数。

   ========== 3. 移动构造/移动赋值实战 + 性能实测 ==========
       创建 50 MB 的 CharBuffer……
       拷贝构造耗时 171719 微秒（把 50MB 逐字节复制一遍）
       移动构造耗时不足 1 微秒（几乎零成本）
       被移动后的 big.size = 0（资源已归 moved 所有）
       移动赋值后 target.size = 50000000，moved.size = 0（旧资源已被释放，新资源被接管）

   ========== 4. std::thread：创建 / join / detach ==========
       本机 std::thread::hardware_concurrency() = 8 个逻辑核
       线程 1 开始执行：任务A
       t1.join() 返回，说明线程 1 已结束
       线程内修改 holder 后 = 10
       分离线程完成（主线程没有等它）
       detach 演示结束（注意：分离线程若访问已销毁的栈变量是未定义行为，工程中慎用）

   ========== 5. 数据竞争：两线程 ++ 同一变量 ==========
       理论正确结果：2000000
       无锁 ++ 后 counter = 1059214（≠ 2000000 → 数据竞争！丢了 940786 次更新）
       mutex 加锁后 safe_counter = 2000000（正确！）
       std::atomic 后 atomic_counter = 2000000（正确！）

   ========== 总结 ==========
       移动语义让"传大对象"从"深拷贝"变成"指针转移"（性能数量级提升）；
       并发三件套：std::thread（线程）、std::mutex（互斥锁）、std::atomic（原子变量）；
       工程建议：能共享就共享读，必须写就加锁；计数类操作用 atomic 更轻。
   程序正常结束。

   逐行解析（结合知识点）：
   - "int& lref = x; lref = 5"：左值引用绑定有名字的变量 x（x 初始值就是 5）。
   - "int&& rref = 5; rref = 5"：右值引用能直接绑定字面量 5 —— 左值引用做不到；
     "修改 rref 后 = 99" 说明右值引用变量本身是左值，可写 —— 它只是"给临时值起名"。
   - 第 2 节四行输出：std::move(s) 后 s 仍是 "hello, world"（长度 12 原封不动）——
     铁证：std::move 只是类型转换，不搬任何东西；直到 "std::string t = std::move(s)"
     触发移动构造，t 拿走缓冲区，s 长度变 0（"有效但未指定"状态）。
   - "拷贝构造耗时 171719 微秒 vs 移动构造耗时不足 1 微秒"：深拷贝 50MB 约 172 毫秒，
     移动只是交换两个指针（不足 1 微秒）—— 相差约 17 万倍，这就是移动语义的威力：
     vector/string 扩容、按值返回大对象时，移动把 O(n) 变成 O(1)。
   - "被移动后的 big.size = 0"：移动构造把源对象置空，防止两块内存指向同一缓冲区
     导致双重释放（这就是移动构造里 other.data = nullptr 的意义）。
   - "移动赋值后 target.size = 50000000，moved.size = 0"：移动赋值先释放 target 自己的
     1 字节旧资源，再接管 moved 的 50MB —— 资源所有权完整交接，无泄漏无双重释放。
   - "hardware_concurrency() = 8"：真实数据 —— 本机 8 个逻辑核（本例程运行时的机器
     就是 8 核，多线程才有意义；单核时代 std::thread 几乎没有价值）。
   - "线程 1 开始执行：任务A / t1.join() 返回"：std::thread 构造即启动，join 让主线程
     等待 —— 不 join 也不 detach 的线程在 main 退出时会触发 std::terminate。
   - "线程内修改 holder 后 = 10"：线程函数（lambda）通过引用捕获修改了主线程的变量 ——
     线程间共享数据就是这么发生的，也正因如此才需要后面的锁。
   - "分离线程完成（主线程没有等它）"：detach 后主线程不等它；本例靠主线程 sleep 100ms
     等分离线程跑完 —— 工程上 detach 极容易制造悬垂访问，能不用就不用。
   - "理论正确结果：2000000 / 无锁 ++ 后 counter = 1059214（丢了 940786 次更新）"：
     数据竞争的铁证！++ 在机器层是"读-改-写"三步，两线程交错时后写覆盖先写，
     丢更新。连跑三次分别得 1059214 / 1277428 / 1057222 —— 结果不确定本身就是 bug。
   - "mutex 加锁后 safe_counter = 2000000"：lock_guard 保证同一时刻只有一个线程进入
     临界区，读-改-写不再交错，结果精确正确；lock_guard 出作用域自动解锁（RAII）。
   - "std::atomic 后 atomic_counter = 2000000"：atomic 把 ++ 变成硬件级原子操作
     （x86 上 lock inc），无锁也正确 —— 单变量计数场景比 mutex 更轻量。
   - 总结三行：移动语义解决"性能"，并发三件套解决"正确性"——这就是现代 C++ 收尾
     的两大主题。 */