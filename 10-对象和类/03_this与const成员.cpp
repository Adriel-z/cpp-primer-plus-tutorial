// ============================================================================
// 文件名 : 03_this与const成员.cpp
// 知识点 : 《C++ Primer Plus》第 10 章「对象和类」——
//          this 指针的本质、const 成员函数（只读承诺 + mutable 例外）、
//          static 成员变量（所有对象共享、类外定义）与 static 成员函数（无 this）
// 学习目标 :
//   1. 打印 this 与对象地址，验证：this 就是"指向调用它的那个对象的指针"
//   2. 理解 const 成员函数 = 只读承诺（this 是 const 指针）；mutable 是唯一例外
//   3. 理解"在 const 成员函数里调非 const 成员函数"为什么是编译错误
//   4. 理解 static 成员变量所有对象共享一份存储、必须在类外定义
//   5. 理解 static 成员函数没有 this，只能访问静态成员
//   6. 用 sizeof 实测证明：成员函数与 static 成员都不占对象空间
// 场景     : 银行账户（延续 01_ 的封装主题，用"全行账户总数/总资产"讲共享）
// 编译运行 :
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_this与const成员.cpp -o /tmp/03_this与const成员.bin
//   （零警告）
// ============================================================================

#include <iostream>   // std::cout：输出
#include <iomanip>    // std::fixed / std::setprecision：金额两位小数
#include <string>     // std::string：户名

class Account {
private:
    std::string m_owner;          // 户名
    double      m_balance;        // 余额（元）
    // mutable = "即使对象/成员函数是 const 也能修改"的成员。
    // 真实用途：调试统计计数器、缓存（memoization）、线程安全里的互斥锁
    // （std::mutex 不是 const 可调用的，const 方法要加锁就得 mutable）。
    // 这里用"展示次数统计"演示：show() 是 const（承诺不改账户数据），
    // 但计数器不是业务数据，允许在 const 函数里自增。
    mutable int m_show_count;     // 本对象 show() 被调用的次数

    // ---- static 成员变量：所有对象【共享同一份】存储 ----
    // 它不属于任何单个对象，属于"类"本身；存在数据段（静态存储期，第 9 章）。
    // 真实场景：银行核心系统统计"全行账户总数/总资产"不可能每个对象存一份，
    // 必须全局一份 —— static 成员就是为这种"类级别数据"准备的。
    static int    s_total_accounts;   // 全行账户总数
    static double s_total_balance;    // 全行总资产（元）

public:
    // 构造函数（参数与成员不同名，用 m_ 前缀区分；若同名必须 this->，见下方注释）
    Account(const std::string& owner, double init_balance);
    ~Account();                     // 析构：账户结清，static 计数相应减少

    // 存款/取款返回 *this 的引用 → 支持链式调用（见演示 2）
    Account& deposit(double amount);
    Account& withdraw(double amount);

    // ---- const 成员函数：函数名后加 const ----
    // 含义：承诺"调用本函数不会修改对象"（this 的类型是 const Account*）。
    // STL 里 std::string::size()/c_str()/operator[] 都是 const —— 读操作全是 const。
    void show() const;              // 展示账户（只读业务数据；内部只改 mutable 计数器）
    double get_balance() const {    // 类内定义的 const 内联成员函数
        return m_balance;           // 只读，返回副本
    }

    // ---- static 成员函数：不属于任何对象，没有 this ----
    // 用 类名::函数名() 直接调用，不需要先创建对象。
    static int    total_accounts() { return s_total_accounts; }   // 读共享总数
    static double total_balance()  { return s_total_balance; }    // 读共享总资产
};

// ---- static 成员变量的【类外定义】----
// 整个程序里只能有一处（不能写在头文件里多次包含），分配在数据段。
// 不写这行会怎样？链接错误："undefined reference to Account::s_total_accounts"。
int    Account::s_total_accounts = 0;   // 初始 0 个账户
double Account::s_total_balance  = 0.0; // 初始 0 元

// 构造函数实现
Account::Account(const std::string& owner, double init_balance)
    : m_owner(owner),                  // 初始化列表：直接初始化成员
      m_balance(init_balance),
      m_show_count(0) {                // 计数器从 0 开始
    ++s_total_accounts;                // 每开一个户，共享总数 +1
    s_total_balance += init_balance;   // 共享总资产累加
    // 打印 this：它就是"正在构造的这个对象的地址"，与 main 里的 &a 应当一致
    std::cout << "[开户] " << m_owner << " 初始 " << std::fixed
              << std::setprecision(2) << init_balance << " 元\n";
    std::cout << "  构造函数内 this = " << this << "\n";
}

// 析构函数实现
Account::~Account() {
    --s_total_accounts;                // 销户：共享总数 -1
    s_total_balance -= m_balance;      // 共享总资产扣减该户余额
    std::cout << "[销户] " << m_owner << " 余额 " << std::fixed
              << std::setprecision(2) << m_balance
              << " 元已结清，剩余账户数 " << s_total_accounts << "\n";
}

// 存款：返回 *this 引用（而不是 void），这是链式调用的关键
Account& Account::deposit(double amount) {
    if (amount > 0.0) {                // 业务校验（延续 01_ 的封装主题）
        m_balance += amount;
        s_total_balance += amount;     // 共享总资产同步累加 —— 行业做法：
                                       // 分户账与总账必须实时一致（否则日终轧账不平）
    }
    std::cout << "  存款 +" << std::fixed << std::setprecision(2)
              << amount << " → 余额 " << m_balance << "\n";
    return *this;                      // 解引用 this 得到"当前对象"的引用返回
}

Account& Account::withdraw(double amount) {
    if (amount > 0.0 && amount <= m_balance) {   // 双校验：金额为正且余额充足
        m_balance -= amount;
        s_total_balance -= amount;     // 共享总资产同步扣减（总账实时更新）
    }
    std::cout << "  取款 -" << std::fixed << std::setprecision(2)
              << amount << " → 余额 " << m_balance << "\n";
    return *this;                      // 同样返回 *this 支持继续链式
}

void Account::show() const {           // const 成员函数：只读承诺
    ++m_show_count;                    // mutable 例外：const 函数里改"非业务"计数器
    // 在 const 成员函数里，this 的类型是 const Account*（指向 const 对象），
    // 所以这里只能读 m_owner/m_balance，不能写 —— 编译器替你保证。
    std::cout << "  show() 内 this = " << this << "；账户[" << m_owner
              << "] 余额 " << std::fixed << std::setprecision(2) << m_balance
              << " 元（本对象 show 已调用 " << m_show_count << " 次）\n";
}

// ----------------------------------------------------------------------------
// 【错误示范 1】const 对象只能调用 const 成员函数：
//   const Account c("赵六", 100.0);
//   c.deposit(50);     // 错误：'this' argument to member function 'deposit'
//                      //       has type 'const Account*'，但 deposit 需要 'Account*'
//   c.show();          // OK：show 是 const，const 对象可以调用
// 本质：const 对象的 this 是 const 指针，调用非 const 成员 = 试图"通过 const
// 指针修改对象"，权限不足 → 编译错误。这正是 const 保证"对象不会被动改"。

// 【错误示范 2】在 const 成员函数里调用非 const 成员函数：
//   void Account::bad() const {
//       deposit(100.0);   // 错误：同上 —— 本函数的 this 是 const Account*，
//                         // 而 deposit 需要非 const 的 this
//   }
// 本质：const 成员函数承诺"不改对象"，若允许它调用可能改对象的函数，
// 承诺就被旁路破坏了。编译器直接拒绝，从机制上堵死这条路。

// 【错误示范 3】static 成员函数没有 this，不能访问非静态成员：
//   static void bad_static() {
//       std::cout << m_owner;   // 错误：invalid use of member 'Account::m_owner'
//                               //       in static member function
//   }
// 本质：static 成员函数不依附于任何对象（可以没有对象就调用），
// 自然没有 this 指针，拿不到"某个对象"的成员；它只能访问 static 成员、
// 自己的参数和全局量。反过来，普通成员函数里可以直接用类名访问 static 成员。

// 【补充】参数与成员同名时的 this-> 用法（经典考点）：
//   Account::Account(const std::string& m_owner, ...)
//       : m_balance(...) {            // 此时类内写 m_owner 默认指【参数】（最近作用域）
//       this->m_owner = m_owner;      // this->m_owner 强制指【成员】= 参数的值
//   }
//   工程上常用 m_ 前缀规避同名，但面试常考 this-> 的区分作用。
// ============================================================================

int main() {
    std::cout << "--- 演示 1：this 指向「调用它的那个对象」（地址一致）---\n";
    Account a("张三", 10000.00);       // 构造 a：内部打印 this
    std::cout << "  main 中 &a   = " << &a << "\n";   // 应与 a 构造时的 this 完全相同
    Account b("李四", 5000.00);        // 构造 b：this 是另一个地址
    std::cout << "  main 中 &b   = " << &b << "\n";   // 与 b 的 this 相同，且 != &a
    // 结论预告：a 和 b 的成员函数是【同一份代码】（在代码段只有一份），
    // 靠调用时传入的 this 区分"这次操作的是 a 还是 b"。

    std::cout << "\n--- 演示 2：链式调用（成员函数返回 *this 的引用）---\n";
    // 每次调用返回 a 本身的引用，于是可以一直 . 下去 —— 一行完成多笔操作
    a.deposit(500.00).deposit(300.00).withdraw(100.00);
    // 真实行业场景：std::ostream 的 operator<< 返回引用实现 cout << a << b；
    // Qt 框架的 setter 返回 *this 实现 setX().setY()；Java 的 StringBuilder 同理。
    a.show();                          // 顺带验证：show 里 this 与 &a 一致

    std::cout << "\n--- 演示 3：const 对象只能调用 const 成员函数 ---\n";
    const Account c("王五", 2000.00);  // const 对象：只读
    c.show();                          // OK：show 是 const（mutable 计数器仍能自增）
    std::cout << "  const 对象 c 的余额 = " << c.get_balance() << " 元（get_balance 也是 const）\n";
    std::cout << "  （若写 c.deposit(100.0) 将编译失败 —— 见上方【错误示范 1】）\n";

    std::cout << "\n--- 演示 4：static 成员 —— 所有对象共享一份存储 ---\n";
    // 不需要任何对象，直接用类名调用 static 成员函数（静态成员函数的典型用法）
    std::cout << "  全行账户总数 = " << Account::total_accounts() << "（a、b、c 三个户）\n";
    std::cout << "  全行总资产   = " << std::fixed << std::setprecision(2)
              << Account::total_balance() << " 元（a:10700 + b:5000 + c:2000）\n";
    // 关键：a、b、c 各自的 show()/deposit() 读写的都是【同一份】
    // s_total_accounts / s_total_balance —— 这就是"共享"的实证。
    // 若 static 成员变量是每个对象一份，总数永远只会是 1，那统计就毫无意义了。

    std::cout << "\n--- 演示 5：sizeof 实测 —— 成员函数与 static 成员都不占对象空间 ---\n";
    // 对象里只存"每个对象各一份"的成员变量：string(32) + double(8) + int(4) = 44
    // → 按 8 字节对齐后是 48。成员函数代码在代码段只有一份；static 成员在数据段只有一份。
    std::cout << "  sizeof(std::string) = " << sizeof(std::string) << "\n";
    std::cout << "  sizeof(Account)     = " << sizeof(Account) << " 字节（32+8+4=44，对齐到 48）\n";

    std::cout << "\nmain() 结束，栈对象逆序自动析构（static 计数随之递减）：\n";
    return 0;                          // c、b、a 依次析构（后构造的先析构）
}

// ============================================================================
// 运行结果与解析（真实编译运行输出，2026-08 于 Ubuntu 26.04 / g++ 15.2 / x86-64）
// 编译：g++ -std=c++17 -Wall -Wextra -pedantic 03_this与const成员.cpp -o /tmp/03_this与const成员.bin
//   （零警告）
// 运行输出（地址部分因 ASLR 每次运行不同，但"一致/不同"的关系不变）：
// ----------------------------------------------------------------------------
//   --- 演示 1：this 指向「调用它的那个对象」（地址一致）---
//   [开户] 张三 初始 10000.00 元
//     构造函数内 this = 0x7fffa49d9f40
//     main 中 &a   = 0x7fffa49d9f40
//   [开户] 李四 初始 5000.00 元
//     构造函数内 this = 0x7fffa49d9f70
//     main 中 &b   = 0x7fffa49d9f70
//
//   --- 演示 2：链式调用（成员函数返回 *this 的引用）---
//     存款 +500.00 → 余额 10500.00
//     存款 +300.00 → 余额 10800.00
//     取款 -100.00 → 余额 10700.00
//     show() 内 this = 0x7fffa49d9f40；账户[张三] 余额 10700.00 元（本对象 show 已调用 1 次）
//
//   --- 演示 3：const 对象只能调用 const 成员函数 ---
//   [开户] 王五 初始 2000.00 元
//     构造函数内 this = 0x7fffa49d9fa0
//     show() 内 this = 0x7fffa49d9fa0；账户[王五] 余额 2000.00 元（本对象 show 已调用 1 次）
//     const 对象 c 的余额 = 2000.00 元（get_balance 也是 const）
//     （若写 c.deposit(100.0) 将编译失败 —— 见上方【错误示范 1】）
//
//   --- 演示 4：static 成员 —— 所有对象共享一份存储 ---
//     全行账户总数 = 3（a、b、c 三个户）
//     全行总资产   = 17700.00 元（a:10700 + b:5000 + c:2000）
//
//   --- 演示 5：sizeof 实测 —— 成员函数与 static 成员都不占对象空间 ---
//     sizeof(std::string) = 32
//     sizeof(Account)     = 48 字节（32+8+4=44，对齐到 48）
//
//   main() 结束，栈对象逆序自动析构（static 计数随之递减）：
//   [销户] 王五 余额 2000.00 元已结清，剩余账户数 2
//   [销户] 李四 余额 5000.00 元已结清，剩余账户数 1
//   [销户] 张三 余额 10700.00 元已结清，剩余账户数 0
// ----------------------------------------------------------------------------
// 逐行解析：
//   1. 演示 1：a 构造时"构造函数内 this = 0x7fffa49d9f40"与 main 里
//      "&a = 0x7fffa49d9f40"完全相同 —— 实锤 this 就是"指向调用它的对象"的指针；
//      b 的 this（0x...9f70）与 a 不同：同一份成员函数代码，靠调用时传入的
//      this 区分"这次操作的是 a 还是 b"。三个对象的地址各不相同
//      （同一栈帧内局部变量的相邻布局由编译器决定，本次运行恰好 0x30 递增，
//      换编译优化/平台可能不同 —— 这正是"不要假设局部变量地址顺序"的原因）。
//   2. 演示 2：deposit 返回 *this 引用后，一行内连做 3 笔操作，余额 10000→10500
//      →10800→10700 全部生效 —— 链式调用成立的前提是"返回的是对象本身的引用"，
//      而非副本（返回副本则修改丢失，这是经典陷阱）。show() 里 this 仍与 &a 一致。
//   3. 演示 3：const 对象 c 能调用 show()/get_balance()（都是 const），
//      而 c.deposit() 在编译期就被拒绝（见错误示范 1）—— const 对象的只读性
//      由编译器保证，不是靠自觉。m_show_count 是 mutable，所以 const 的 show()
//      里自增成功（"已调用 1 次"）：mutable 专为"非业务性、实现细节"数据设计。
//   4. 演示 4：total_accounts()=3、total_balance()=17700 —— 这是 a、b、c 三个
//      对象各自开户时累加出来的【同一份】数据（10000+5000+2000 起点，加链式
//      操作净 +700）。若 static 变量是每对象一份，总数永远=1 —— 共享是实证。
//   5. 演示 5：sizeof(Account)=48 只含成员变量（string 32 + double 8 + int 4，
//      8 字节对齐后 48）；成员函数与 static 成员变量不计入 —— 前者代码段一份、
//      后者数据段一份，都不属于"每个对象各一份"的存储。
//   6. 析构段：王五(2000)→李四(5000)→张三(10700) 逆序析构（c 最后构造最先析构），
//      static 总数 3→2→1→0，总资产同步扣减 —— 构造与析构严格配对（呼应 02_），
//      static 成员在全程序生命周期内始终是"唯一的一份账本"。
// ============================================================================
