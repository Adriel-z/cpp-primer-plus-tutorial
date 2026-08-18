/*
 * ============================================================
 * 01_三法则与深拷贝.cpp —— 指针成员：类的"分水岭"
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 12 章 类和动态内存分配
 * 学习目标：
 *   1. 看清"默认成员函数"到底做了什么：逐成员拷贝（浅拷贝）
 *   2. 亲眼目睹浅拷贝灾难：两个对象共享同一块堆内存 → double free 崩溃
 *   3. 掌握深拷贝三件套 —— 三法则（Rule of Three）
 *   4. 用"谁在构造/拷贝/赋值/析构"的生命周期日志看懂对象的一生
 * 编译运行（Linux 专用，fork/waitpid 用于安全演示崩溃）：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 01_三法则与深拷贝.cpp -o /tmp/c12_01.bin
 *   /tmp/c12_01.bin
 * ============================================================
 */
#include <iostream>   // std::cout / std::cerr
#include <cstring>    // std::strlen / std::strcpy
#include <cstdlib>    // std::_Exit（子进程兜底退出）
#include <csignal>    // SIGABRT（判断子进程死因）
#include <unistd.h>   // fork()：POSIX 进程分裂
#include <sys/wait.h> // waitpid()：父进程等待子进程

// ================= 第 1 幕：故意"缺斤短两"的类 =================
// 只写了构造函数和析构函数，故意不写拷贝构造/拷贝赋值 ——
// 此时编译器会"悄悄"生成默认版本：逐成员拷贝（memberwise copy）。
// 对 int、double 这类普通成员，逐成员拷贝是对的；
// 对指针成员，它拷贝的是"地址"本身 —— 这就是浅拷贝（shallow copy）。
class ShallowString {
public:
    // 构造函数：在堆上分配 len+1 字节，把 C 字符串内容拷进去
    ShallowString(const char* s) {
        len_ = std::strlen(s);            // 字符个数（不含结尾 '\0'）
        data_ = new char[len_ + 1];       // +1 留给 '\0'，在堆上分配
        std::strcpy(data_, s);            // 复制内容（含 '\0'）
        std::cerr << "  [ShallowString 构造] data_ = "
                  << static_cast<const void*>(data_) << '\n';
    }
    // 析构函数：释放本对象持有的堆内存
    ~ShallowString() {
        std::cerr << "  [ShallowString 析构] data_ = "
                  << static_cast<const void*>(data_) << '\n';
        delete[] data_;                   // 归还堆内存
    }
    // 只读访问器：返回内部指针（仅用于打印地址做对比）
    const char* data() const { return data_; }
private:
    char* data_;     // 指向堆上字符串（本对象是这块内存的唯一所有者）
    size_t len_;     // 字符串长度
};

// ================= 第 2 幕：完整的三法则深拷贝类 =================
// 三法则（Rule of Three）：只要类里有动态内存（需要自定义析构），
// 就一定要同时自定义：拷贝构造函数 + 拷贝赋值运算符 + 析构函数。
// 本类的每个成员函数都打印日志，让"谁在构造/拷贝/赋值/析构"一目了然。
class String {
public:
    // ---- 构造函数：从 C 字符串构造 ----
    explicit String(const char* s = "") {
        len_ = std::strlen(s);            // 长度（不含 '\0'）
        data_ = new char[len_ + 1];       // 堆上分配 len+1 字节
        std::strcpy(data_, s);            // 复制内容（含 '\0'）
        ++alive_;                         // 存活对象数 +1
        std::cout << "  [构造] \"" << data_ << "\" 分配 " << (len_ + 1)
                  << " 字节 @ " << static_cast<const void*>(data_)
                  << "，存活对象 " << alive_ << '\n';
    }
    // ---- 析构函数：释放自己那块堆内存 ----
    ~String() {
        std::cout << "  [析构] \"" << data_ << "\" 释放 @ "
                  << static_cast<const void*>(data_)
                  << "，剩余存活对象 " << (alive_ - 1) << '\n';
        delete[] data_;                   // 归还堆内存
        --alive_;                         // 存活对象数 -1
    }
    // ---- 拷贝构造函数：深拷贝（为副本单独分配一块内存）----
    String(const String& other) {
        len_ = other.len_;                // 长度相同
        data_ = new char[len_ + 1];       // 关键：重新分配一块独立内存
        std::strcpy(data_, other.data_);  // 把"内容"复制过去（不是复制指针）
        ++alive_;
        std::cout << "  [拷贝构造] 从 \"" << other.data_ << "\" 复制出独立副本 @ "
                  << static_cast<const void*>(data_) << "，存活对象 " << alive_ << '\n';
    }
    // ---- 拷贝赋值运算符：先释放旧的，再深拷贝新的 ----
    String& operator=(const String& other) {
        if (this != &other) {             // 自赋值防护（s = s 时直接跳过）
            // 先申请新内存、再释放旧内存：若 new 抛异常（内存不足），
            // 本对象仍持有旧数据 —— 强异常安全保证
            char* newData = new char[other.len_ + 1];
            std::strcpy(newData, other.data_);   // 复制内容到新内存
            delete[] data_;               // 释放自己原来的内存
            data_ = newData;              // 换上新指针
            len_ = other.len_;
            std::cout << "  [拷贝赋值] 旧内存已释放，内容替换为 \"" << data_
                      << "\"，存活对象 " << alive_ << '\n';
        } else {
            std::cout << "  [拷贝赋值] 自赋值 s = s 被拦截，什么都不做\n";
        }
        return *this;                     // 返回引用以支持链式赋值 a = b = c
    }
    // ---- 访问器 ----
    size_t size() const { return len_; }              // 字符串长度
    const char* c_str() const { return data_; }       // C 风格字符串
private:
    char* data_;          // 指向堆上字符串（本对象独占）
    size_t len_;          // 字符串长度
    static size_t alive_; // 存活对象计数（静态成员：属于类，所有对象共享一份）
};
size_t String::alive_ = 0;    // 静态成员必须在类外定义（分配存储）

// 按值传参：形参 s 由"拷贝构造"从实参复制一份 —— 函数内改动不影响调用者
void printByValue(String s) {
    std::cout << "  printByValue 收到副本: \"" << s.c_str() << "\"\n";
}   // 函数返回时形参 s 析构

// 按值返回：C++17 保证拷贝省略（guaranteed copy elision）——
// 返回值直接构造到调用处的目标对象上，不产生任何拷贝/移动
String makeString(const char* s) {
    return String(s);     // 返回临时对象（prvalue）
}

int main() {
    // ========== 第 1 幕：浅拷贝灾难 ==========
    // fork 分裂出子进程：让"必崩"的代码只跑在子进程里，
    // 父进程用 waitpid 观察子进程的死因 —— 崩溃不会波及父进程
    std::cout << "========== 第 1 幕：浅拷贝灾难（默认拷贝 = 指针值拷贝） ==========\n"
              << std::endl;   // endl 立即刷新：保证这行在 fork 之前出现在输出里
    pid_t pid = fork();       // fork 返回 0 说明当前是子进程；>0 是父进程拿到的子进程 id
    if (pid == 0) {
        // ===== 子进程：演示浅拷贝 → double free → 崩溃 =====
        // 用 std::cerr 打印：cerr 无缓冲，abort 崩溃前一定会刷到终端/文件
        std::cerr << "【子进程】ShallowString 没写拷贝控制函数，编译器生成默认版本\n";
        {
            ShallowString a("Hello");   // 构造：分配一块堆内存
            // 默认拷贝构造 = 逐成员拷贝：b.data_ 被复制成 a.data_ 的值（同一个地址！）
            ShallowString b = a;
            std::cerr << "【子进程】a.data_ = " << static_cast<const void*>(a.data())
                      << "，b.data_ = " << static_cast<const void*>(b.data())
                      << " —— 两个对象共享同一块堆内存！\n";
            std::cerr << "【子进程】作用域结束，b 先析构、a 后析构，同一块内存被 delete 两次...\n";
        }   // b 析构：第一次 delete[]（正常）；a 析构：第二次 delete[]（double free！）
        std::cerr << "【子进程】上面已崩溃，这行不会执行到\n";
        std::_Exit(0);   // 兜底：万一没崩，也不能让子进程继续跑父进程的代码
    }
    // ===== 父进程：等待子进程，读取它的死因 =====
    int status = 0;                       // 存放子进程退出状态
    waitpid(pid, &status, 0);             // 阻塞直到子进程结束
    if (WIFSIGNALED(status)) {            // 子进程是被信号杀死的？
        std::cout << "子进程被信号 " << WTERMSIG(status) << " 杀死 —— ";
        if (WTERMSIG(status) == SIGABRT) {
            std::cout << "SIGABRT：glibc 堆管理器检测到 double free，主动 abort()\n";
        } else {
            std::cout << "未知信号\n";
        }
    }
    std::cout << "父进程安然无恙 —— fork 隔离让\"必崩\"的演示可以安全运行\n" << std::endl;

    // ========== 第 2 幕：深拷贝（三法则）让一切恢复正常 ==========
    std::cout << "========== 第 2 幕：深拷贝（三法则） ==========\n";
    {
        String s1("Hello");               // 构造：堆上分配 6 字节
        std::cout << "  s1 = " << s1.c_str() << "（len = " << s1.size() << "）\n";
        String s2(s1);                    // 拷贝构造：深拷贝 → 独立内存
        std::cout << "  s2 与 s1 的地址："
                  << static_cast<const void*>(s1.c_str()) << " vs "
                  << static_cast<const void*>(s2.c_str()) << " —— 各自独立，不再共享\n";
        String s3("World");               // 构造：堆上分配 6 字节
        s3 = s1;                          // 拷贝赋值：先释放 "World"，再深拷贝 "Hello"
        std::cout << "  s3 被赋值为 s1：内容 = " << s3.c_str() << '\n';
        s3 = s3;                          // 自赋值：走 this != &other 防护
        std::cout << "  自赋值后 s3 不变 = " << s3.c_str() << '\n';
        printByValue(s1);                 // 值传递：触发一次拷贝构造（函数返回时再析构一次）
        String s4 = makeString("Made");   // 值返回：C++17 保证省略，无拷贝/移动日志
        std::cout << "  s4 = " << s4.c_str() << "（拷贝省略：返回值直接构造到 s4）\n";
    }   // 离开作用域：s4、s3、s2、s1 按声明逆序析构，各自释放自己的内存
    std::cout << "作用域结束：4 个对象各自释放，无双重释放、无泄漏 —— 三法则生效\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：
   g++ -std=c++17 -Wall -Wextra -pedantic 01_三法则与深拷贝.cpp -o /tmp/c12_01.bin
   （零警告通过）
   运行输出（本机实测；堆地址每次运行略有不同，ASLR 随机化）：
   ========== 第 1 幕：浅拷贝灾难（默认拷贝 = 指针值拷贝） ==========

   【子进程】ShallowString 没写拷贝控制函数，编译器生成默认版本
     [ShallowString 构造] data_ = 0x62f032d04030
   【子进程】a.data_ = 0x62f032d04030，b.data_ = 0x62f032d04030 —— 两个对象共享同一块堆内存！
   【子进程】作用域结束，b 先析构、a 后析构，同一块内存被 delete 两次...
     [ShallowString 析构] data_ = 0x62f032d04030
     [ShallowString 析构] data_ = 0x62f032d04030
   free(): double free detected in tcache 2
   子进程被信号 6 杀死 —— SIGABRT：glibc 堆管理器检测到 double free，主动 abort()
   父进程安然无恙 —— fork 隔离让"必崩"的演示可以安全运行

   ========== 第 2 幕：深拷贝（三法则） ==========
     [构造] "Hello" 分配 6 字节 @ 0x62f032d04030，存活对象 1
     s1 = Hello（len = 5）
     [拷贝构造] 从 "Hello" 复制出独立副本 @ 0x62f032d04050，存活对象 2
     s2 与 s1 的地址：0x62f032d04030 vs 0x62f032d04050 —— 各自独立，不再共享
     [构造] "World" 分配 6 字节 @ 0x62f032d04070，存活对象 3
     [拷贝赋值] 旧内存已释放，内容替换为 "Hello"，存活对象 3
     s3 被赋值为 s1：内容 = Hello
     [拷贝赋值] 自赋值 s = s 被拦截，什么都不做
     自赋值后 s3 不变 = Hello
     [拷贝构造] 从 "Hello" 复制出独立副本 @ 0x62f032d04070，存活对象 4
     printByValue 收到副本: "Hello"
     [析构] "Hello" 释放 @ 0x62f032d04070，剩余存活对象 3
     [构造] "Made" 分配 5 字节 @ 0x62f032d04070，存活对象 4
     s4 = Made（拷贝省略：返回值直接构造到 s4）
     [析构] "Made" 释放 @ 0x62f032d04070，剩余存活对象 3
     [析构] "Hello" 释放 @ 0x62f032d04090，剩余存活对象 2
     [析构] "Hello" 释放 @ 0x62f032d04050，剩余存活对象 1
     [析构] "Hello" 释放 @ 0x62f032d04030，剩余存活对象 0
   作用域结束：4 个对象各自释放，无双重释放、无泄漏 —— 三法则生效

   逐行解析（结合知识点）：
   - 第 1 幕的 a.data_ 与 b.data_ 打印出完全相同的地址 0x62f032d04030：
     默认拷贝构造把指针成员"按值"复制 —— 两个对象指向同一块堆内存，
     这正是浅拷贝的本质（拷贝的是"地址"而不是"内容"）。
   - 随后 b 先析构（delete[] 第一次，正常归还），a 再析构时对同一地址
     delete[] 第二次 → glibc 堆管理器检测到 double free，打印
     "free(): double free detected in tcache 2" 并 abort()（信号 6，SIGABRT）。
     这就是"浅拷贝灾难"的最典型后果：双重释放。
   - "子进程被信号 6 杀死"：崩溃只发生在 fork 出的子进程里，父进程用
     waitpid 观察到死因后继续运行 —— 未定义行为演示的安全姿势。
     （Ubuntu 的 core_pattern 指向 apport，崩溃进程写 core 约耗时 1 秒，
     所以每次运行整体约 1.2 秒 —— 与教学内容无关，纯环境因素。）
   - 第 2 幕 s1 与 s2 的地址 0x...4030 vs 0x...4050 不同：深拷贝拷贝构造
     为副本重新分配了一块独立内存，两个对象各管各的堆内存。
   - "[拷贝赋值] 旧内存已释放，内容替换为 Hello"：s3 = s1 先把 s3 原来的
     "World" 内存释放，再深拷贝 "Hello" —— 先释放旧、再分配新，配合
     "先分配新、再释放旧"的顺序保证异常安全（new 失败时对象不受损）。
   - "[拷贝赋值] 自赋值 s = s 被拦截"：this != &other 防护避免了
     "先释放再拷贝自己"导致的悬垂崩溃。
   - printByValue(s1) 前后各出现一次 [拷贝构造]/[析构]：按值传参
     一定产生一次拷贝构造（形参副本）与一次析构（函数返回时）——
     这就是"值语义"的隔离性代价。
   - "Made" 只出现一次 [构造]、没有 [拷贝构造]/[移动构造] 日志：
     C++17 保证拷贝省略（guaranteed copy elision），按值返回的临时对象
     直接构造在调用处的 s4 上 —— 一次构造、一次析构，零拷贝。
   - 结尾 4 次 [析构] 与开头的构造一一对应，存活对象数 4→3→2→1→0：
     每个对象只释放自己的内存 —— 三法则让"对象生命周期 × 堆内存"
     的账目完全对得上，这是本章要建立的核心心智模型。 */
