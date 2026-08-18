// ============================================================================
// 01_组合与私有继承.cpp
// 对应知识点：《C++ Primer Plus（第6版）》第14章「C++中的代码重用」
//   —— has-a 关系：组合（成员对象）与私有/保护继承
// 学习目标：
//   1. 用组合实现 has-a 关系（"汽车有一个发动机"），掌握成员对象初始化
//   2. 亲眼验证构造顺序：先成员、后自身；析构顺序与之相反
//   3. 掌握私有继承（class D : private B）的接口"藏匿"与 using 恢复
//   4. 对比公有/私有/保护三种继承的可见性差异
//   5. 理解"优先组合"这一 C++ 核心准则（Effective C++ Item 32）
// 编译运行：
//   g++ -std=c++17 -Wall -Wextra -pedantic 01_组合与私有继承.cpp -o /tmp/01_组合与私有继承.bin
//   /tmp/01_组合与私有继承.bin
// ============================================================================

#include <iostream>   // std::cout / std::endl：控制台输出
#include <string>     // std::string：字符序列（x86-64 libstdc++ 下 sizeof 为 32 字节）
#include <vector>     // std::vector：动态数组，私有继承演示中复用其存储实现

// ============================================================================
// 第一部分：组合（has-a）——"汽车有一个发动机"
// 现实依据：2023 款大众迈腾 380TSI 搭载 EA888 Gen3 2.0T 涡轮增压发动机，
//   最大功率 162 kW（约 220 马力），峰值扭矩 350 N·m（工信部备案真实数据）。
//   该发动机同时被大众/奥迪/斯柯达多品牌多车型共用——部件独立成类、
//   被整车"组合"复用，正是真实汽车行业的模块化设计。
// ============================================================================

// 发动机类：独立部件类，可被任意车型组合（复用）
class Engine {
private:
    std::string type_;  // 发动机型号字符串（如 "EA888 Gen3 2.0T"）
    int hp_;            // 最大马力（单位 HP，1 HP ≈ 0.7355 kW，220 HP ≈ 162 kW）
    bool running_;      // 运转状态标记：true 表示已点火运转
public:
    // 带参构造函数：explicit 禁止 int/字符串隐式转换成 Engine（防止误用）
    explicit Engine(const std::string& type, int hp)
        : type_(type), hp_(hp), running_(false) {   // 初始化列表：按成员【声明顺序】执行
        // 打印构造时机，用于验证"先构造成员对象、后构造外层对象"
        std::cout << "    [Engine] 构造: " << type_ << " " << hp_ << " HP\n";
    }

    // 启动发动机：把状态置为运转，并汇报真实动力参数
    void start() {
        running_ = true;    // 修改状态标记
        std::cout << "    [Engine] " << type_ << " 点火成功，最大输出 "
                  << hp_ << " HP / 350 N·m\n";
    }

    // 查询马力：const 成员函数保证不修改对象状态，可对 const 对象调用
    int horsepower() const { return hp_; }

    // 析构函数：验证"先析构外层、后析构成员"（与构造顺序完全相反）
    ~Engine() {
        std::cout << "    [Engine] 析构: " << type_ << " 熄火\n";
    }
};

// 车载导航模块：第二个成员对象，用来演示"多个成员的构造顺序"
class Gps {
private:
    int satellites_;    // 当前跟踪的可见卫星数（GPS 一般同时可见 8~12 颗）
public:
    // 带参构造函数：接收卫星数
    explicit Gps(int sats) : satellites_(sats) {
        std::cout << "    [Gps] 构造: 跟踪 " << satellites_ << " 颗卫星\n";
    }

    // 析构函数：打印析构时机，用于观察"声明逆序析构"
    ~Gps() {
        std::cout << "    [Gps] 析构\n";
    }
};

// 汽车类：用"成员对象"实现 has-a（组合）——Car 拥有 Engine 与 Gps。
// 组合只需在类里声明普通成员，不需要任何继承语法，直观且低耦合。
class Car {
private:
    std::string brand_;  // 品牌车型名（如 "迈腾 380TSI"）
    Engine engine_;      // 成员对象 1：汽车"有一个"发动机（声明在前）
    Gps    gps_;         // 成员对象 2：汽车"有一个"导航（声明在后）
public:
    // 构造函数的初始化列表：成员对象在这里被真正构造。
    // ★ 关键点：成员按【声明顺序】构造（engine_ 先、gps_ 后），
    //   与初始化列表的【书写顺序】无关；书写颠倒会触发 -Wreorder 警告。
    Car(const std::string& brand, const std::string& engType, int hp)
        : brand_(brand), engine_(engType, hp), gps_(12) {
        // 所有成员构造完毕之后，才执行自身构造函数体
        std::cout << "  [Car] 构造完成: " << brand_ << " 整车下线（含发动机与导航）\n";
    }

    // 开车：把动作"委托"给成员对象——组合的典型用法（消息转发）
    void drive() {
        std::cout << "  [Car] " << brand_ << " 准备出发\n";
        engine_.start();                     // 通过 "." 调用成员对象的公开接口
        std::cout << "  [Car] 巡航中，发动机马力: " << engine_.horsepower() << " HP\n";
    }

    // 析构：先析构 Car 自身，再按【声明逆序】析构成员（gps_ 先、engine_ 后）
    ~Car() {
        std::cout << "  [Car] 析构: " << brand_ << " 报废回收\n";
    }
};

// ============================================================================
// 第二部分：私有继承（class D : private B）
// 真实场景：库作者实现"只追加日志"类，内部想复用 std::vector 的存储与自动
//   扩容能力，但【绝不】暴露 vector 的完整接口——否则用户就能 clear/随机
//   访问，破坏日志"只能追加、不可篡改"的业务语义。私有继承把基类所有
//   公有/保护成员降为私有，接口被"藏"起来，只有 using 显式恢复的才可见。
// ============================================================================

// AppendLog：私有继承 std::vector<std::string>，复用其存储实现
class AppendLog : private std::vector<std::string> {
public:
    // using 声明：把被私有化"藏"起来的成员恢复为公有。
    // 只恢复 push_back 与 size 两个，恰好对应"仅追加日志"的业务语义。
    using std::vector<std::string>::push_back;   // 恢复追加接口（可 push 字符串）
    using std::vector<std::string>::size;        // 恢复条数查询接口

    // 本类自己的业务方法：计算所有日志条目的平均字节长度
    double avgLen() const {
        if (size() == 0) return 0.0;             // 空日志返回 0，避免除零
        double total = 0.0;                      // 累计字节数（用 double 防溢出）
        for (const auto& line : *this) {         // 私有继承下基类成员在派生类内部可见
            total += static_cast<double>(line.size());   // 累加每条日志的字节数
        }
        return total / static_cast<double>(size());      // 平均值 = 总字节 / 条数
    }
    // 未被 using 恢复的 clear()/operator[]/begin() 等全部对外不可见——
    // 外部调用 log.clear() 将编译失败，这正是"藏接口"的证明（见 main）。
};

// ============================================================================
// 第三部分：保护继承（class D : protected B）与三种继承可见性对比
// 规则速记：
//   公有继承   : 基类 public  → 派生类 public   （is-a 关系，可多态使用）
//   私有继承   : 基类 public/protected → 派生类 private（has-a 的实现手段）
//   保护继承   : 基类 public/protected → 派生类 protected（介于两者之间）
// 无论哪种继承，基类的 private 成员都不可直接访问（只能经基类公有接口）。
// ============================================================================

// 基类：同时含有公有/保护/私有三类成员，用于观察各继承方式下的可见性
class Base {
public:
    void publicMethod() const {}   // 公有方法：三种继承下，派生类内部都可见
protected:
    int protectedData = 1;         // 保护数据：派生类内部可见，类外不可见
private:
    int privateData = 2;           // 私有数据：任何派生类都不可直接访问
};

// 保护继承：Base 的 publicMethod/protectedData 在派生类中变成 protected
class ProtectedDerived : protected Base {
public:
    // 派生类内部可以访问基类的公有与保护成员（继承存在的意义）
    int readData() const { return protectedData; }   // 内部读保护成员 OK
    void call() const { publicMethod(); }            // 内部调公有方法 OK
    // 若写 return privateData; 会编译失败——private 不随继承传递
};

// 私有继承：Base 的 publicMethod/protectedData 在派生类中变成 private
class PrivateDerived : private Base {
public:
    // 内部仍可访问（此时它们是 PrivateDerived 的私有成员）
    int readData() const { return protectedData; }   // 内部访问 OK
};

// ============================================================================
// 主函数：依次运行四组演示
// ============================================================================
int main() {
    std::cout << "===== 演示1：组合（has-a）与构造/析构顺序 =====\n";
    {
        // 花括号限定作用域：离开作用域即析构，便于观察析构顺序
        Car car("迈腾 380TSI", "EA888 Gen3 2.0T", 220);   // 构造：成员先、自身后
        car.drive();                                       // 委托给成员对象干活
    }                                                      // 此处 car 析构
    std::cout << "\n===== 演示2：私有继承 + using 恢复接口 =====\n";
    {
        AppendLog log;                     // 空日志对象（底层 vector 无元素）
        log.push_back("ERROR: disk full");  // 追加第 1 条（经 using 恢复的接口）
        log.push_back("INFO: retry 3");     // 追加第 2 条
        log.push_back("ERROR: timeout");    // 追加第 3 条
        // 计算平均长度：3 条分别 16+13+14=43 字节，平均 43/3 = 14.3333（真实输出验证）
        std::cout << "日志条数 = " << log.size() << "，平均长度 = "
                  << log.avgLen() << " 字节\n";
        // ★ 取消下面两行注释会编译失败——私有继承"藏接口"的直接证据：
        // log.clear();                             // clear 未被 using 恢复 → 私有
        // std::vector<std::string>& v = log;       // 私有继承禁止派生类→基类隐式转换
    }
    std::cout << "\n===== 演示3：保护继承内部可访问 =====\n";
    {
        ProtectedDerived pd;               // 保护继承对象
        PrivateDerived   pvd;              // 私有继承对象
        std::cout << "ProtectedDerived.readData() = " << pd.readData() << "\n";
        std::cout << "PrivateDerived.readData()   = " << pvd.readData() << "\n";
        // 类外访问保护成员会编译失败：若写 pd.protectedData 将报错
    }
    std::cout << "\n===== 演示4：组合 vs 私有继承 选择建议 =====\n";
    std::cout << "C++ Core Guidelines（C.45）与 Effective C++ Item 32 一致推荐：\n"
                 "优先组合。原因：组合关系在头文件里显式可见、耦合更低、\n"
                 "不引入基类接口泄露与多重继承二义性；私有继承仅适用于\n"
                 "需要访问基类 protected 成员、或需重写基类虚函数的场景。\n";
    return 0;   // 返回 0 表示程序正常结束
}

// ============================================================================
// 运行结果与解析（真实编译运行输出，逐行解析）
// 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 01_组合与私有继承.cpp
//           -o /tmp/01_组合与私有继承.bin   （零警告通过）
// 运行命令：/tmp/01_组合与私有继承.bin
// ----------------------------------------------------------------------------
// ===== 演示1：组合（has-a）与构造/析构顺序 =====
//     [Engine] 构造: EA888 Gen3 2.0T 220 HP
//     [Gps] 构造: 跟踪 12 颗卫星
//   [Car] 构造完成: 迈腾 380TSI 整车下线（含发动机与导航）
//   [Car] 迈腾 380TSI 准备出发
//     [Engine] EA888 Gen3 2.0T 点火成功，最大输出 220 HP / 350 N·m
//   [Car] 巡航中，发动机马力: 220 HP
//   [Car] 析构: 迈腾 380TSI 报废回收
//     [Gps] 析构
//     [Engine] 析构: EA888 Gen3 2.0T 熄火
// ===== 演示2：私有继承 + using 恢复接口 =====
// 日志条数 = 3，平均长度 = 14.3333 字节
// ===== 演示3：保护继承内部可访问 =====
// ProtectedDerived.readData() = 1
// PrivateDerived.readData()   = 1
// ===== 演示4：组合 vs 私有继承 选择建议 =====
// C++ Core Guidelines（C.45）与 Effective C++ Item 32 一致推荐：
// 优先组合。原因：组合关系在头文件里显式可见、耦合更低、
// 不引入基类接口泄露与多重继承二义性；私有继承仅适用于
// 需要访问基类 protected 成员、或需重写基类虚函数的场景。
// ----------------------------------------------------------------------------
// 输出逐行解析：
//   [构造顺序] 第 1~3 行印证"先成员、后自身"：Engine 构造 → Gps 构造 →
//     Car 构造完成。注意 Engine 与 Gps 的输出顺序与声明顺序一致（engine_
//     在前、gps_ 在后）；即使把初始化列表写成 gps_ 在前，实际构造仍是
//     Engine 先——成员构造顺序只由【声明顺序】决定（这是 -Wreorder 的由来）。
//   [委托调用] 第 5~6 行：car.drive() 没有自己打印动力参数，而是调用
//     engine_.start() 让发动机自己汇报——组合的"消息转发"模式：外层类
//     只负责编排，具体能力由成员对象提供，各司其职、互不越权。
//   [析构顺序] 第 8~10 行与构造完全相反：Car 析构 → Gps 析构 → Engine
//     析构（成员按声明逆序析构）。这是 C++ 保证的 RAII 对称性：先释放
//     依赖方、再释放被依赖方，杜绝"发动机已熄火但整车还声称在运行"。
//   [私有继承藏接口] 演示2：日志条数 = 3，平均长度 = 14.3333 字节——
//     14.3333 = (16+13+14)/3，与手算一致；avgLen() 通过私有继承来的
//     size() 与 begin/end 遍历实现，但外部看不到 vector 的 clear/[] 等
//     其余接口（取消注释 log.clear() 即编译失败），只有 using 恢复的
//     push_back/size 对外可见——这正是"库作者隐藏实现"的真实做法。
//   [保护/私有继承可见性] 演示3：两个派生类内部都能读到 protectedData=1
//     （公有/保护成员不随继承方式消失，只是访问级别下降）；区别在类外：
//     公有继承可把派生类当基类用，私有/保护继承则禁止派生类→基类转换。
//   [选择建议] 演示4 输出即行业准则：C.45 与 Effective C++ Item 32
//     都推荐组合优先；私有继承只在"需要 protected 成员/重写虚函数"时用。
// ============================================================================
