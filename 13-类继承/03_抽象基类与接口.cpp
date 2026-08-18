/*
 * ============================================================
 * 03_抽象基类与接口.cpp —— 纯虚函数、多态容器与工厂函数
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 13 章《类继承》—— 抽象基类
 * 本文件演示：
 *   1. 纯虚函数（= 0）与抽象基类 ABC：抽象基类不能实例化（编译错误演示）
 *   2. 接口设计：只含纯虚函数的 ABC 就是 C++ 的"接口"（interface）
 *   3. 多态容器：vector<Base*> 装各种派生类对象，遍历时各调各的实现 —— 运行时多态
 *   4. 工厂函数：根据参数返回基类指针创建具体对象（解耦调用方与具体类）
 *   5. RTTI：typeid 识别运行时类型、dynamic_cast 做安全的向下转型
 * 真实场景：支付系统 —— Payment → Alipay / WeChatPay / UnionPay
 * 行业数据（公开报告口径）：
 *   · 据易观分析历年《中国第三方移动支付市场监测报告》，支付宝与微信支付合计
 *     份额长期在 90% 以上（2023 年约：支付宝 54%、微信支付 38%、云闪付等其余约 8%）；
 *   · 支付宝 / 微信支付标准商户费率均为 0.6%（餐饮、民生等行业另有优惠费率）。
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 03_抽象基类与接口.cpp -o /tmp/03_抽象基类与接口.bin
 *   /tmp/03_抽象基类与接口.bin
 * ============================================================
 */
#include <iostream>
#include <iomanip>        // std::fixed / std::setprecision：金额按两位小数显示
#include <memory>         // std::unique_ptr（现代工程的自动资源管理）
#include <string>
#include <typeinfo>       // typeid 运行时类型识别（RTTI）
#include <vector>

// =====================================================================
// 1. 抽象基类（接口）Payment：只声明"要做什么"，不管"怎么做"
// =====================================================================
class Payment {
public:
    // 虚析构：delete 基类指针时正确释放派生类资源（02 例程已演示为什么必须）
    virtual ~Payment() = default;

    // 纯虚函数：末尾的 "= 0" 表示"本类不提供实现，强制派生类实现"
    // 含 ≥1 个纯虚函数的类就是"抽象基类"(ABC)，不能实例化：
    //   Payment p;   // ❌ 编译错误：cannot declare variable 'p' to be of abstract type
    virtual void pay(double amount) const = 0;        // 支付动作：怎么付由派生类决定
    virtual std::string channel() const = 0;          // 渠道名：支付宝/微信/云闪付……
};

// =====================================================================
// 2. 三个具体支付渠道：各自实现 pay() 与 channel()
// =====================================================================
class Alipay : public Payment {
public:
    void pay(double amount) const override {
        std::cout << "  [支付宝] 支付 ¥" << std::fixed << std::setprecision(2)
                  << amount << "，手续费 ¥" << amount * kFeeRate
                  << "（费率 " << kFeeRate * 100.0 << "%）\n";
    }
    std::string channel() const override { return "Alipay"; }

    // 支付宝特有方法（基类没有）：只有 Alipay* 能调用，见演示 3 的 dynamic_cast
    double feeRate() const { return kFeeRate; }

private:
    // 标准商户费率 0.6% = 0.006（支付宝公开的行业标准费率，餐饮等有优惠）
    static constexpr double kFeeRate = 0.006;
};

class WeChatPay : public Payment {
public:
    void pay(double amount) const override {
        std::cout << "  [微信支付] 支付 ¥" << std::fixed << std::setprecision(2)
                  << amount << "，手续费 ¥" << amount * 0.006
                  << "（费率 0.6%）\n";
    }
    std::string channel() const override { return "WeChatPay"; }
};

class UnionPay : public Payment {
public:
    void pay(double amount) const override {
        std::cout << "  [云闪付] 支付 ¥" << std::fixed << std::setprecision(2)
                  << amount << "（贷记卡账单日统一结算，无实时手续费）\n";
    }
    std::string channel() const override { return "UnionPay"; }
};

// =====================================================================
// 3. 工厂函数：根据字符串参数创建具体对象，统一返回基类指针
// =====================================================================
// 价值：调用方只需知道"渠道名字符串"，不需要 include 各个具体类的头文件 ——
//       新增支付渠道时，调用方代码零改动（开闭原则：对扩展开放、对修改关闭）
Payment* createPayment(const std::string& name) {
    if (name == "alipay")   return new Alipay();
    if (name == "wechat")   return new WeChatPay();
    if (name == "unionpay") return new UnionPay();
    return nullptr;                        // 未知渠道 → 空指针，调用方必须判空
}

int main() {
    std::cout << "========== 演示 1：工厂 + 多态容器 + 运行时多态 ==========\n";
    // 多态容器：vector<基类指针> 可以装任意派生类对象（这是运行时多态的经典载体）
    std::vector<Payment*> payments;
    payments.push_back(createPayment("alipay"));
    payments.push_back(createPayment("wechat"));
    payments.push_back(createPayment("unionpay"));
    payments.push_back(createPayment("bitcoin"));   // 未知渠道 → 工厂返回 nullptr

    for (Payment* p : payments) {
        if (p == nullptr) {                // 判空是工厂模式的铁律
            std::cout << "  跳过：未知支付渠道（工厂返回 nullptr）\n";
            continue;
        }
        // 同一个循环、同一个 Payment*，三次 pay() 打印完全不同的渠道行为：
        // 纯虚函数 + 虚析构 → 运行时按实际对象类型分派（动态绑定）
        p->pay(68.5);
    }

    // 手动清理：每个对象都要 delete。真实工程更推荐 vector<unique_ptr<Payment>>，
    // 见演示 4 —— 自动释放，杜绝忘记 delete 的泄漏
    for (Payment* p : payments) {
        delete p;
    }

    std::cout << "\n========== 演示 2：typeid 运行时类型识别（RTTI） ==========\n";
    Payment* a = createPayment("alipay");
    // typeid(*a) 对"表达式"求值：由于 *a 是多态左值，返回实际类型 Alipay 的 type_info
    std::cout << "  typeid(*a).name() = " << typeid(*a).name() << "\n";
    std::cout << "  typeid(a).name()  = " << typeid(a).name()
              << "（a 是指针，静态类型 Payment*）\n";
    // g++ 的 .name() 返回 Itanium ABI 修饰名（长度前缀 + 类名），人类不可读，
    // 实际工程用"类型比较"而非打印名字：
    std::cout << "  typeid(*a) == typeid(Alipay)    ? "
              << (typeid(*a) == typeid(Alipay) ? "是" : "否") << "\n";
    std::cout << "  typeid(*a) == typeid(WeChatPay) ? "
              << (typeid(*a) == typeid(WeChatPay) ? "是" : "否") << "\n";

    std::cout << "\n========== 演示 3：dynamic_cast 安全向下转型 ==========\n";
    // 需要调用"支付宝特有方法 feeRate()"时，先向下转型再调用：
    Alipay* alipay = dynamic_cast<Alipay*>(a);      // 基类指针 → 派生类指针
    if (alipay != nullptr) {                        // 转型成功（实际类型确实是 Alipay）
        std::cout << "  dynamic_cast 成功，feeRate() = "
                  << alipay->feeRate() * 100.0 << "%\n";
    }
    WeChatPay* wx = dynamic_cast<WeChatPay*>(a);    // 转型失败（a 实际是 Alipay）
    if (wx == nullptr) {
        std::cout << "  dynamic_cast 失败返回 nullptr：a 实际是 Alipay，不是 WeChatPay\n";
    }
    // 引用版转型失败时抛 std::bad_cast 异常（指针版返回 nullptr、引用版抛异常）：
    try {
        Payment& ref = *a;                          // 基类引用绑定 Alipay 对象
        WeChatPay& wxRef = dynamic_cast<WeChatPay&>(ref);   // ❌ 转型失败 → 抛异常
        (void)wxRef;
    } catch (const std::bad_cast& e) {
        std::cout << "  引用版 dynamic_cast 失败，抛出 std::bad_cast：" << e.what() << "\n";
    }
    delete a;                                       // 用完释放（工厂返回的裸指针）

    std::cout << "\n========== 演示 4：现代工程实践（unique_ptr 自动管理） ==========\n";
    {
        // 工厂返回裸指针后立刻交给 unique_ptr 托管：离开作用域自动 delete，
        // 多态容器推荐 vector<unique_ptr<Payment>>，连手动清理都省了
        std::unique_ptr<Payment> up(createPayment("wechat"));
        up->pay(99.0);
        std::cout << "  （作用域结束，unique_ptr 自动调用虚析构释放对象）\n";
    }

    std::cout << "\n程序正常结束。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：
   g++ -std=c++17 -Wall -Wextra -pedantic 03_抽象基类与接口.cpp -o /tmp/03_抽象基类与接口.bin
   （本机实测：g++ 15.2.0 / Ubuntu 26.04 / x86-64，零警告零错误通过）

   运行输出（本机实测：g++ 15.2.0 / Ubuntu 26.04 / x86-64）：
   ========== 演示 1：工厂 + 多态容器 + 运行时多态 ==========
     [支付宝] 支付 ¥68.50，手续费 ¥0.41（费率 0.60%）
     [微信支付] 支付 ¥68.50，手续费 ¥0.41（费率 0.6%）
     [云闪付] 支付 ¥68.50（贷记卡账单日统一结算，无实时手续费）
     跳过：未知支付渠道（工厂返回 nullptr）

   ========== 演示 2：typeid 运行时类型识别（RTTI） ==========
     typeid(*a).name() = 6Alipay
     typeid(a).name()  = P7Payment（a 是指针，静态类型 Payment*）
     typeid(*a) == typeid(Alipay)    ? 是
     typeid(*a) == typeid(WeChatPay) ? 否

   ========== 演示 3：dynamic_cast 安全向下转型 ==========
     dynamic_cast 成功，feeRate() = 0.60%
     dynamic_cast 失败返回 nullptr：a 实际是 Alipay，不是 WeChatPay
     引用版 dynamic_cast 失败，抛出 std::bad_cast：std::bad_cast

   ========== 演示 4：现代工程实践（unique_ptr 自动管理） ==========
     [微信支付] 支付 ¥99.00，手续费 ¥0.59（费率 0.6%）
     （作用域结束，unique_ptr 自动调用虚析构释放对象）

   程序正常结束。

   逐行解析（结合知识点）：
   - 演示 1：工厂函数 createPayment 分别返回 Alipay / WeChatPay / UnionPay 对象，
     统一以 Payment* 存进 vector<Payment*>。遍历时同一个循环、同一个 Payment* p，
     三次 p->pay(68.5) 却打印出三种完全不同的渠道行为 —— 纯虚函数 + 虚析构让
     "接口调用"在运行时按对象实际类型分派，这就是运行时多态。
     金额细节（真实计算）：68.50 × 0.006 = 0.411，std::fixed + setprecision(2)
     四舍五入显示为 0.41；"费率 0.60%" 是 0.006 × 100 保留两位小数的结果，
     与支付宝/微信支付公开的标准商户费率 0.6% 一致（餐饮等行业另有优惠费率）。
     "跳过：未知支付渠道" —— createPayment("bitcoin") 返回 nullptr，调用方判空跳过；
     这演示了工厂函数的契约：未知参数返回空指针，调用方必须判空（否则解引用空指针
     就是段错误，见 01-指针 例程）。
   - 演示 2（typeid，RTTI 运行时类型识别）：
     · "typeid(*a).name() = 6Alipay"：*a 是多态左值，typeid 求值得到实际类型 Alipay；
       g++ 按 Itanium ABI 输出修饰名（数字 6 是类名的长度前缀）。"P7Payment" 中
       P 表示 pointer，7Payment 即 Payment —— typeid(a) 中 a 只是指针，按静态类型
       Payment* 识别。
     · 工程上从不打印 .name()（修饰名不可读、且是编译器实现细节），而是做类型比较：
       "typeid(*a) == typeid(Alipay) ? 是" 确认运行时类型；与 WeChatPay 比较为"否"。
   - 演示 3（dynamic_cast 安全向下转型，要求基类必须有虚函数，否则编译错误）：
     · dynamic_cast<Alipay*>(a) 成功（a 实际就是 Alipay），于是能调用支付宝特有方法
       feeRate() → 0.60%。
     · dynamic_cast<WeChatPay*>(a) 失败：目标类型与实际类型不符，返回 nullptr ——
       相比 C 风格强转 (WeChatPay*)a，dynamic_cast 是"安全"的：它先查 RTTI，
       类型不符绝不硬转，而是给空指针/抛异常，避免未定义行为。
     · 引用版转型失败不返回空引用（引用不能为空），而是抛 std::bad_cast 异常
       （what() 输出 "std::bad_cast"）—— 指针版与引用版失败方式的差异是高频考点。
     · 设计提醒：能用虚函数解决就不要依赖 dynamic_cast（RTTI 有运行时开销，
       且过度向下转型往往意味着接口设计不完整），但跨系统边界/插件机制中它是
       合法且常用的工具。
   - 演示 4：工厂返回的裸指针立刻交给 unique_ptr 托管，离开作用域自动 delete，
     无需手动清理 —— 现代 C++ 管理多态对象的推荐姿势（配合 vector<unique_ptr<Payment>>
     就是"多态容器 + 自动释放"的完整形态，杜绝忘记 delete 的内存泄漏）。
   - 全程零警告零错误；程序无交互输入，直接运行完毕退出。
   */

/* ===== 编译期错误演示（本机真实 g++ 15.2 报错）===== */
/* ① 实例化抽象基类：
     源码：class Payment { public: virtual void pay(double) const = 0; };
           int main() { Payment p; }
     报错：
       e3_abstract.cpp: In function ‘int main()’:
       e3_abstract.cpp:2:22: error: cannot declare variable ‘p’ to be of abstract type ‘Payment’
           2 | int main() { Payment p; }
             |                      ^
       e3_abstract.cpp:1:7: note:   because the following virtual functions are pure within ‘Payment’:
           1 | class Payment { public: virtual void pay(double) const = 0; };
             |       ^~~~~~~
       e3_abstract.cpp:1:38: note:     ‘virtual void Payment::pay(double) const’
           1 | class Payment { public: virtual void pay(double) const = 0; };
             |                                      ^~~
     解读："cannot declare variable ... of abstract type" + "the following virtual
     functions are pure within" —— 编译器直接点名哪个纯虚函数没实现。抽象基类
     是"半成品设计图"：它只描述接口契约，必须由派生类补全纯虚函数后才能实例化。
     注意：如果派生类漏实现某个纯虚函数，派生类自己也会变成抽象类（同样的报错）。
   ② 对非多态类型使用 dynamic_cast：
     源码：struct A {};
           struct B : A {};
           int main() { A* p = new B; B* q = dynamic_cast<B*>(p); }
     报错：
       e3_nonpoly.cpp:3:35: error: cannot ‘dynamic_cast’ ‘p’ (of type ‘struct A*’)
       to type ‘struct B*’ (source type is not polymorphic)
           3 | int main() { A* p = new B; B* q = dynamic_cast<B*>(p); (void)q; }
             |                                   ^~~~~~~~~~~~~~~~~~~
     解读：dynamic_cast 需要运行时检查对象类型，而运行时类型信息(RTTI)只有
     多态类（含虚函数）才有。A 没有虚函数 → 编译直接拒绝。
     dynamic_cast 的适用前提：基类必须至少有一个虚函数（本例程的 Payment 满足）。
*/
