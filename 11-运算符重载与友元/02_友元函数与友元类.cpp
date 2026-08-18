/*
 * ============================================================
 * 02_友元函数与友元类.cpp —— friend：给"非成员函数"发一张私人房间通行证
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 11 章《使用类》—— 友元
 * 学习目标：
 *   1. 理解为什么需要友元：cout << obj 里 cout 在左边，只能写成非成员函数；
 *      非成员函数默认进不了私有成员 → friend 关键字授权
 *   2. 掌握 friend 函数的声明与定义，对比"成员函数重载 vs 友元函数重载"
 *   3. 掌握 friend 类：友元类可访问对方的所有私有成员
 *   4. 了解友元的边界：不是成员、不继承、不传递、不互惠
 *   5. 行业范例：operator<< 是真实 C++ 类的"标配"（日志、测试框架打印对象）
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 02_友元函数与友元类.cpp -o /tmp/ov11_02
 *   /tmp/ov11_02
 * ============================================================
 */
#include <iostream>
#include <string>

// ---------- 银行账户类：演示友元的最佳载体 ----------
// 余额用"分"（整数）而不是 double：金融行业的真实做法 —— 浮点数存钱会累积误差
// （0.1 + 0.2 == 0.30000000000000004，没人希望银行余额差 4e-17 元）。
class BankAccount {
private:
    std::string owner_;       // 户主姓名
    long long balanceCents_;  // 余额，单位：分（1 元 = 100 分）
    double rate_;             // 年利率，如 0.025 表示 2.5%

public:
    BankAccount(const std::string& owner, long long cents, double rate)
        : owner_(owner), balanceCents_(cents), rate_(rate) {}

    // ---- 成员函数重载：+= 存款、-= 取款 ----
    // 这类"左操作数一定是本对象"的运算，成员版本是天经地义的选择：
    // acc += 50000 被翻译成 acc.operator+=(50000)，this 就是 acc。
    // 返回引用是为了支持链式 (acc += 100) += 200。
    BankAccount& operator+=(long long cents) {
        balanceCents_ += cents;
        return *this;
    }
    BankAccount& operator-=(long long cents) {
        balanceCents_ -= cents;
        return *this;
    }

    // ---- 友元函数 1：operator<<（输出运算符）----
    // 为什么必须是非成员 + friend，讲透：
    // ① std::cout << acc 等价于 operator<<(std::cout, acc) —— cout 是左操作数；
    // ② 若写成成员 acc.operator<<(cout)，调用就变成 acc << cout，方向反了；
    // ③ std::cout 的类型是标准库的 std::ostream，你不可能给它添加成员函数；
    // ④ 所以只能写非成员 operator<<(ostream&, const BankAccount&)；
    // ⑤ 但它要读私有字段 balanceCents_ → 在类内用 friend 声明授权。
    friend std::ostream& operator<<(std::ostream& os, const BankAccount& acc);

    // ---- 友元函数 2：现金在左边的加法 ----
    // 30000 + acc：左边是 int，没有成员函数可调用 → 必须非成员；
    // 要拷贝 acc 并读其私有余额 → friend。
    friend BankAccount operator+(long long cash, const BankAccount& acc);

    // ---- 友元函数 3：转账（自由函数做"跨对象业务"）----
    // 转账要同时改两个账户的私有余额。若不用友元，就得暴露两个公开的
    // "扣款/加款"方法让调用方分两步做 —— 两步之间账户状态可能被别人读到。
    // 友元把"先扣后加"封装成一个函数，调用方拿不到中间状态。
    friend void transfer(BankAccount& from, BankAccount& to, long long cents);

    // ---- 友元类：审计员 ----
    // friend class 声明让 AccountAuditor 的所有成员函数都能访问本类全部私有成员。
    // 注意：这只是一个"声明"（AccountAuditor 的完整定义在后面给出）。
    friend class AccountAuditor;

    // 公开只读接口：非友元（比如 main）想读余额只能走这里 —— 对比友元的直接访问
    long long balance() const { return balanceCents_; }
};

// ---------- 友元函数定义（类外）----------
// 两个要点：① 类外定义时不需要再写 friend 关键字；
// ② 也不需要 BankAccount:: 前缀 —— friend 函数不是成员，没有 this。
std::ostream& operator<<(std::ostream& os, const BankAccount& acc) {
    // 分 → 元.分：100000 分 = 1000.00 元；个位补零（%100 < 10 时前面加 0）
    os << acc.owner_ << " 余额 " << acc.balanceCents_ / 100 << "."
       << (acc.balanceCents_ % 100 < 10 ? "0" : "") << acc.balanceCents_ % 100
       << " 元 (年利率 " << acc.rate_ * 100 << "%)";
    return os;               // 返回流引用 → 支持 cout << a << b 链式
}

// 经典惯用法：operator+ 用 operator+= 实现（成员负责就地改，非成员负责拷贝）
BankAccount operator+(long long cash, const BankAccount& acc) {
    BankAccount tmp = acc;   // 先拷贝一份（类里全是值成员，默认拷贝构造就够）
    tmp += cash;             // 复用成员 operator+=（只在 tmp 上改，原 acc 不动）
    return tmp;              // 返回新账户
}

// 转账：同时读写两个账户的私有成员 —— 友元特权
void transfer(BankAccount& from, BankAccount& to, long long cents) {
    if (from.balanceCents_ < cents) {              // 余额不足检查（直接读私有字段）
        std::cout << "转账失败：" << from.owner_ << " 余额不足（需要 "
                  << cents << " 分，实际 " << from.balanceCents_ << " 分）\n";
        return;
    }
    from.balanceCents_ -= cents;                   // 先扣
    to.balanceCents_ += cents;                     // 后加
    std::cout << "转账成功：" << from.owner_ << " -> " << to.owner_
              << " 共 " << cents << " 分\n";
}

// ---------- 友元类定义 ----------
// AccountAuditor 是 BankAccount 的友元，所以它的成员函数可以读 acc 的私有字段。
class AccountAuditor {
public:
    // 审计：一次性读全部三个私有字段（户名、余额、利率），不需要三个 getter
    void audit(const BankAccount& acc) const {
        // 月利息 = 余额 × 年利率 ÷ 12；static_cast 截成整数分
        long long monthly = static_cast<long long>(acc.balanceCents_ * acc.rate_ / 12);
        std::cout << "[审计] 户主 " << acc.owner_ << "，余额 " << acc.balanceCents_
                  << " 分，年利率 " << acc.rate_ * 100 << "%，月利息约 "
                  << monthly << " 分\n";
    }
};

int main() {
    // ---------- 1. 友元 operator<<：cout << obj（行业标配）----------
    BankAccount alice("Alice", 100000, 0.025);    // 1000.00 元，年利率 2.5%
    BankAccount bob("Bob", 50000, 0.015);         // 500.00 元，年利率 1.5%
    std::cout << alice << '\n';                   // 友元函数：operator<<(cout, alice)
    std::cout << bob << '\n';

    // ---------- 2. 成员函数重载：+= / -= 就地修改 ----------
    alice += 50000;                               // 存款 500 元（成员 operator+=）
    alice -= 20000;                               // 取款 200 元
    std::cout << "alice 存取后：" << alice << '\n';   // 1000+500-200 = 1300.00

    // ---------- 3. 友元 vs 成员：现金在左边的加法 ----------
    BankAccount merged = 30000 + alice;           // int 在左边 → 友元非成员版
    std::cout << "30000 + alice = " << merged << '\n';   // 1300.00 + 300.00
    std::cout << "alice 未被改变：" << alice << '\n';     // 非成员版是"拷贝+加"，原对象不动

    // ---------- 4. 链式输出：返回流引用的价值 ----------
    std::cout << "链式： " << alice << " | " << bob << '\n';

    // ---------- 5. 友元自由函数：转账 ----------
    transfer(alice, bob, 25000);                  // 成功：alice 130000-25000=105000
    transfer(alice, bob, 99999999);               // 失败：105000 < 99999999
    std::cout << "转账后 alice：" << alice << '\n';     // 1050.00 元
    std::cout << "转账后 bob：" << bob << '\n';         // 750.00 元

    // ---------- 6. 友元类：审计员 ----------
    AccountAuditor auditor;
    auditor.audit(alice);                         // 直接读 alice 的私有字段
    std::cout << "公开接口 balance() 读余额：" << alice.balance() << " 分\n";

    // ---------- 7. 友元的边界（以下全部是编译错误，取消注释即可验证）----------
    // ① 友元不是成员：没有 this，不能用 acc.xxx() 的形式调用友元函数 ——
    //    alice.audit();       // 错误：audit 是 AccountAuditor 的成员，不是 BankAccount 的
    // ② 友元不继承：派生类不会自动获得基类的友元关系
    // ③ 友元不传递：A 是 B 的朋友、B 是 C 的朋友，不代表 A 是 C 的朋友
    // ④ 友元不互惠：AccountAuditor 能读 alice 私有成员，但 alice（BankAccount）
    //    不能读 auditor 的私有成员 —— 友谊是单方向的
    // ⑤ 友元声明在类内哪个区（public/private）都行：friend 不是成员，不受访问控制

    std::cout << "程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 02_友元函数与友元类.cpp -o /tmp/ov11_02
   编译结果：零警告通过（g++ 15.2 / Ubuntu 26.04 / x86-64）
   运行输出（本机实测，重定向自真实执行）：
   Alice 余额 1000.00 元 (年利率 2.5%)
   Bob 余额 500.00 元 (年利率 1.5%)
   alice 存取后：Alice 余额 1300.00 元 (年利率 2.5%)
   30000 + alice = Alice 余额 1600.00 元 (年利率 2.5%)
   alice 未被改变：Alice 余额 1300.00 元 (年利率 2.5%)
   链式： Alice 余额 1300.00 元 (年利率 2.5%) | Bob 余额 500.00 元 (年利率 1.5%)
   转账成功：Alice -> Bob 共 25000 分
   转账失败：Alice 余额不足（需要 99999999 分，实际 105000 分）
   转账后 alice：Alice 余额 1050.00 元 (年利率 2.5%)
   转账后 bob：Bob 余额 750.00 元 (年利率 1.5%)
   [审计] 户主 Alice，余额 105000 分，年利率 2.5%，月利息约 218 分
   公开接口 balance() 读余额：105000 分
   程序正常结束。

   逐行解析（结合知识点）：
   - "Alice 余额 1000.00 元 (年利率 2.5%)"：友元 operator<< 把私有字段格式化输出。
     打印"1000.00"靠的是分→元换算（100000/100=1000，%100=0 补成 "00"）——
     友元能读到 balanceCents_，才能做这种展示层格式化。
   - "alice 存取后：...1300.00..."：成员 operator+=/-= 就地改余额（1000+500-200=1300），
     返回引用让链式写法成为可能。
   - "30000 + alice = ...1600.00..."：int 在左边，编译器调用友元非成员 operator+(30000, alice)；
     内部先拷贝 alice 再 +=30000 → 新账户 1600.00。
   - "alice 未被改变：...1300.00..."：证明非成员版是"值语义"——原对象不动。
     这正对应 01 例程"谁在左边决定调用方式"的结论。
   - "链式：... | ..."：operator<< 返回 ostream& 才能 cout << a << b 一路链下去。
   - "转账成功：Alice -> Bob 共 25000 分"：友元自由函数同时扣减/增加两个账户的
     私有余额，一次调用完成，调用方看不到中间状态（130000-25000=105000，
     50000+25000=75000）。
   - "转账失败：Alice 余额不足（需要 99999999 分，实际 105000 分）"：友元直接比较
     私有余额，拦住了超额转账 —— 业务规则封装在函数内。
   - "转账后 alice：1050.00 / bob：750.00"：与上面两次转账的算术完全吻合。
   - "[审计] 户主 Alice，余额 105000 分，年利率 2.5%，月利息约 218 分"：友元类
     AccountAuditor 一次读全三个私有字段；月利息 105000×0.025÷12=218.75 → 截为 218 分。
     对比下一行：非友元的 main 只能通过公开接口 balance() 拿到一个字段。
   - 第 7 节五条"编译错误"注释：友元不是成员（无 this、不能 acc.xxx() 调用）、
     不继承、不传递、不互惠、声明位置不受访问控制影响 —— 这些是面试必考细节。 */
