// ============================================================================
// 02_多重继承与模板类.cpp
// 对应知识点：《C++ Primer Plus（第6版）》第14章「C++中的代码重用」
//   —— 多重继承（MI）、菱形继承与虚基类、类模板
// 学习目标：
//   1. 多重继承语法（class D : public A, public B）与基类构造顺序
//   2. 亲眼看到菱形继承的两大问题：祖先数据复制两份 + 二义性
//   3. 用虚基类（virtual 继承）解决菱形问题——iostream 继承体系真实案例
//   4. 定义类模板 Stack<T>，掌握默认模板参数与非类型模板参数
//   5. 模板与继承/组合的配合（STL 容器全部是类模板）
// 编译运行：
//   g++ -std=c++17 -Wall -Wextra -pedantic 02_多重继承与模板类.cpp -o /tmp/02_多重继承与模板类.bin
//   /tmp/02_多重继承与模板类.bin
// ============================================================================

#include <iostream>   // std::cout：控制台输出
#include <string>     // std::string：字符序列
#include <vector>     // std::vector：类模板容器，Stack 的默认底层
#include <cstddef>    // std::size_t：无符号尺寸类型（非类型模板参数用）

// ============================================================================
// 第一部分：多重继承（multiple inheritance, MI）
// 真实场景：车载多媒体主机同时"是一个"音乐播放器、"是一个"收音机——
//   「多功能设备」天然是多重继承的候选（单一继承只能二选一）。
// ============================================================================

// 基类1：音乐播放器
class MusicPlayer {
private:
    std::string track_;   // 当前曲目名
public:
    // 带参构造函数：初始化曲目并打印构造时机
    explicit MusicPlayer(const std::string& track) : track_(track) {
        std::cout << "  [MusicPlayer] 构造, 曲目: " << track_ << "\n";
    }
    // 播放动作：对外能力之一
    void play() const {
        std::cout << "  [MusicPlayer] 播放: " << track_ << "\n";
    }
    // 析构：打印时机，验证"按基类声明逆序析构"
    ~MusicPlayer() { std::cout << "  [MusicPlayer] 析构\n"; }
};

// 基类2：收音机（真实 FM 广播频段为 87.5~108 MHz）
class Radio {
private:
    double fmMHz_;    // FM 频率（单位 MHz）
public:
    // 带参构造函数：接收频率（105.1 MHz 是成都本地真实调频频率）
    explicit Radio(double freq) : fmMHz_(freq) {
        std::cout << "  [Radio] 构造, 频率: " << fmMHz_ << " MHz\n";
    }
    // 调谐动作：对外能力之二
    void tune() const {
        std::cout << "  [Radio] 调谐到 FM " << fmMHz_ << " MHz\n";
    }
    // 析构：打印时机
    ~Radio() { std::cout << "  [Radio] 析构\n"; }
};

// 派生类：多重继承语法——基类列表用逗号分隔，各自可带访问级别
class CarMedia : public MusicPlayer, public Radio {
public:
    // 初始化列表：基类按【声明顺序】构造（MusicPlayer 先、Radio 后）
    CarMedia() : MusicPlayer("成都"), Radio(105.1) {
        std::cout << "  [CarMedia] 构造完成（播放器 + 收音机二合一）\n";
    }
    // 析构：按声明逆序（Radio 先、MusicPlayer 后）
    ~CarMedia() { std::cout << "  [CarMedia] 析构\n"; }
};

// ============================================================================
// 第二部分：菱形继承（问题示范）——两个基类都继承同一个祖先
// 真实场景：高校助教（TeachingAssistant）"既是学生又是员工"，学生继承
//   Person、员工也继承 Person → Person 被复制两份（内存浪费 + 数据可能
//   不一致），且访问祖先成员时产生二义性。这是 MI 最著名的坑。
// ============================================================================

// 祖先类：人
class Person {
private:
    std::string name_;   // 姓名
public:
    // 带参构造函数：初始化姓名
    explicit Person(const std::string& n) : name_(n) {
        std::cout << "    [Person] 构造: " << name_ << "\n";
    }
    // 查询姓名
    std::string name() const { return name_; }
    // 析构
    ~Person() { std::cout << "    [Person] 析构: " << name_ << "\n"; }
};

// 学生：公有继承 Person
class Student : public Person {
public:
    // 中间层必须初始化自己的那份 Person
    explicit Student(const std::string& n) : Person(n) {
        std::cout << "    [Student] 构造\n";
    }
    // 学生能力
    void study() const { std::cout << "    [Student] 上课中\n"; }
    // 析构
    ~Student() { std::cout << "    [Student] 析构\n"; }
};

// 员工：公有继承 Person
class Worker : public Person {
public:
    // 中间层必须初始化自己的那份 Person
    explicit Worker(const std::string& n) : Person(n) {
        std::cout << "    [Worker] 构造\n";
    }
    // 员工能力
    void work() const { std::cout << "    [Worker] 上班中\n"; }
    // 析构
    ~Worker() { std::cout << "    [Worker] 析构\n"; }
};

// 助教：同时继承 Student 与 Worker → 菱形！两个基类各含一份 Person
class TeachingAssistant : public Student, public Worker {
public:
    // ★ 问题1：这里 Student 与 Worker 各自用自己的 Person 副本初始化，
    //   同一个姓名被复制进两份互不相干的 Person 子对象（内存翻倍）。
    TeachingAssistant(const std::string& n) : Student(n), Worker(n) {
        std::cout << "    [TeachingAssistant] 构造（菱形：Person 有两份）\n";
    }
    // 报告身份：必须用作用域限定 Student:: 才能消除二义性
    void report() const {
        // ★ 问题2：若直接写 name() 会编译失败（二义性：两份 Person 都有
        //   name()），这里必须显式指明走 Student 子对象那一份。
        std::cout << "    [TeachingAssistant] 通过 Student 子对象读姓名: "
                  << Student::name() << "\n";
    }
    // 析构
    ~TeachingAssistant() { std::cout << "    [TeachingAssistant] 析构\n"; }
};

// ============================================================================
// 第三部分：虚基类（正确示范）——virtual 继承解决菱形问题
// 规则：中间层用 virtual public Person 声明"Person 只保留一份"；
//       这份唯一的 Person 由【最派生类】的初始化列表直接初始化，
//       中间层对虚基类的初始化会被忽略（但语法上允许写）。
// ============================================================================

// 学生（虚继承版）：声明 Person 为虚基类
class VStudent : virtual public Person {
public:
    // 这里对 Person 的初始化仅在 VStudent 作为最派生类时生效；
    // 作为 VTeachingAssistant 的子对象时会被忽略（由最派生类接管）
    explicit VStudent(const std::string& n) : Person(n) {
        std::cout << "    [VStudent] 构造\n";
    }
    // 学生能力（与之前相同）
    void study() const { std::cout << "    [VStudent] 上课中\n"; }
    // 析构
    ~VStudent() { std::cout << "    [VStudent] 析构\n"; }
};

// 员工（虚继承版）：同样声明 Person 为虚基类
class VWorker : virtual public Person {
public:
    // 同上：这里的 Person 初始化在菱形场景下被忽略
    explicit VWorker(const std::string& n) : Person(n) {
        std::cout << "    [VWorker] 构造\n";
    }
    // 员工能力
    void work() const { std::cout << "    [VWorker] 上班中\n"; }
    // 析构
    ~VWorker() { std::cout << "    [VWorker] 析构\n"; }
};

// 助教（虚继承版）：唯一的 Person 由这里直接初始化，name() 不再二义
class VTeachingAssistant : public VStudent, public VWorker {
public:
    // ★ 规则：虚基类必须由最派生类初始化，且【总是最先构造】——
    //   因此 Person(n) 写在最前面，且整个对象只有一份 Person
    VTeachingAssistant(const std::string& n)
        : Person(n), VStudent(n), VWorker(n) {
        std::cout << "    [VTeachingAssistant] 构造（虚基类：Person 只有一份）\n";
    }
    // 报告身份：现在可以直接调 name()，无需作用域限定（只有一份！）
    void report() const {
        std::cout << "    [VTeachingAssistant] 直接读姓名: " << name() << "\n";
    }
    // 析构
    ~VTeachingAssistant() { std::cout << "    [VTeachingAssistant] 析构\n"; }
};

// ============================================================================
// 真实行业案例：std::iostream 继承体系（虚基类的教科书级应用）
//   基本继承图（cppreference 确认）：
//        basic_ios（虚基类, virtual public）
//         ├── basic_istream
//         ├── basic_ostream
//         └── basic_iostream ← 同时继承 basic_istream 与 basic_ostream
//   std::cin 是 basic_istream、std::cout 是 basic_ostream；std::fstream/
//   std::stringstream 则继承 basic_iostream。若 basic_ios 不是虚基类，
//   输入输出流对象将各带一份格式化状态（精度/进制/宽度标志），读写同
//   一个流时状态无法共享。虚基类保证格式状态只有一份——本案例即
//   C++ 标准库内部真实使用 virtual 继承的证据。
// ============================================================================

// ============================================================================
// 第四部分：类模板
// 真实场景：STL 所有容器（vector/list/map/array/stack 适配器…）都是类模板
//   ——同一份存储与算法代码复用任意元素类型，类型安全在编译期检查，
//   不需要为每种元素类型复制一份手写代码。模板正是"代码重用"的极致。
// ============================================================================

// 栈模板：默认底层容器是 std::vector<T>（模板 + 组合：Stack has-a vector<T>）
template <typename T, typename Container = std::vector<T>>
class Stack {
private:
    Container data_;    // 底层容器：默认 vector<T>，也可显式换成 deque<T> 等
public:
    // 压栈：追加到尾部（vector 尾部操作均摊 O(1)）
    void push(const T& v) { data_.push_back(v); }
    // 弹栈：移除尾部元素（不返回，避免拷贝开销；用 top 先看）
    void pop() { data_.pop_back(); }
    // 栈顶：返回尾部元素的常引用（不拷贝）
    const T& top() const { return data_.back(); }
    // 元素个数：转发底层容器的 size
    std::size_t size() const { return data_.size(); }
    // 判空：转发底层容器的 empty
    bool empty() const { return data_.empty(); }
    // 底层容量：转发 vector 的 capacity（用于观察真实扩容策略）
    std::size_t capacity() const { return data_.capacity(); }
};

// 显式实例化：强制编译器现在就生成 Stack<int> 的全部成员函数，
// 而不是等用到时才隐式生成。用途：①减少多个编译单元重复隐式实例化的
// 编译时间；②在库中把特定实例导出给使用者（配合头文件声明）。
template class Stack<int>;

// 带计数的栈：模板 + 继承的配合——继承自模板实例 Stack<T>
template <typename T>
class CountingStack : public Stack<T> {
private:
    int pushes_ = 0;    // 累计压栈次数（业务统计）
public:
    // 重定义 push：先计数，再转交基类的 push（名字隐藏后需显式调用）
    void push(const T& v) {
        ++pushes_;              // 计数 +1
        Stack<T>::push(v);      // 调用基类实现（不写 Stack<T>:: 会无限递归）
    }
    // 查询累计压栈次数
    int pushCount() const { return pushes_; }
};

// 定长数组模板：std::array<T, N> 的真实形态（第 18 章也会再见到它）
// ★ 非类型模板参数：第二个参数 N 的类型是 std::size_t，值必须在编译期
//   确定（字面量 / constexpr 变量），不能是运行时变量——这是"非类型"
//   的含义：模板参数除了类型，还可以是整数值、枚举、指针等。
template <typename T, std::size_t N>
class FixedArray {
private:
    T data_[N];         // 直接在栈上开 N 个元素，不堆分配（与 std::array 一致）
public:
    // 长度就是模板参数 N：编译期已知，无需存储，也不会 O(1) 之外的开销
    std::size_t size() const { return N; }
    // 下标访问（非 const 版本：返回可写引用）
    T& operator[](std::size_t i) { return data_[i]; }
    // 下标访问（const 版本：只读）
    const T& operator[](std::size_t i) const { return data_[i]; }
};

// ============================================================================
// 主函数：依次运行四组演示
// ============================================================================
int main() {
    std::cout << "===== 演示1：多重继承语法与构造顺序 =====\n";
    {
        CarMedia media;          // 构造：MusicPlayer → Radio → CarMedia
        media.play();            // 播放器能力
        media.tune();            // 收音机能力（两个基类的接口都能用）
    }                            // 析构：CarMedia → Radio → MusicPlayer

    std::cout << "\n===== 演示2：菱形继承的两大问题 =====\n";
    {
        TeachingAssistant ta("李明");      // Person 被构造两次（复制两份）
        ta.report();                        // 必须 Student::name() 消除二义
        ta.study();                         // 学生能力
        ta.work();                          // 员工能力
        std::cout << "    sizeof(TeachingAssistant) = "
                  << sizeof(TeachingAssistant) << " 字节（含两份 std::string）\n";
        // 若写 std::cout << ta.name() 将编译失败：二义性（两份 Person 都有 name）
    }

    std::cout << "\n===== 演示3：虚基类解决菱形问题 =====\n";
    {
        VTeachingAssistant vta("李明");     // Person 只构造一次
        vta.report();                       // 直接 name()，无二义
        vta.study();                        // 学生能力
        vta.work();                         // 员工能力
        std::cout << "    sizeof(VTeachingAssistant) = "
                  << sizeof(VTeachingAssistant) << " 字节（一份 std::string + 两个虚基类指针）\n";
        std::cout << "    → 虚继承消除了 Person 的重复副本\n";
    }

    std::cout << "\n===== 演示4：类模板 Stack<T> 与非类型模板参数 =====\n";
    {
        Stack<int> s;                        // 用默认参数 Container=vector<int>
        std::size_t prevCap = 0;             // 记录上一次容量，只打印"翻倍时刻"
        for (int i = 1; i <= 32; ++i) {      // 连续压入 32 个元素
            s.push(i);                       // 压栈
            if (s.capacity() != prevCap) {   // 容量发生变化的时刻才打印
                std::cout << "    压入第 " << i << " 个后: size=" << s.size()
                          << ", capacity=" << s.capacity() << "（容量翻倍）\n";
                prevCap = s.capacity();      // 更新记录
            }
        }
        // 栈语义验证：后进先出（LIFO），栈顶应为最后压入的 32
        std::cout << "    栈顶 top() = " << s.top() << "，压入 32 个后 size="
                  << s.size() << "（LIFO 验证）\n";

        // 默认模板参数演示：只写 <std::string>，第二个参数自动取 vector
        Stack<std::string> logs;             // 字符串栈
        logs.push("INFO");                   // 压入第 1 条
        logs.push("ERROR");                  // 压入第 2 条
        std::cout << "    Stack<std::string> 栈顶 = " << logs.top() << "\n";

        // 非类型模板参数演示：FixedArray<double, 8> 的 8 就是编译期常量
        constexpr std::size_t kSensors = 8;  // 编译期常量：车身 8 路传感器
        FixedArray<double, kSensors> sensors;  // 用 constexpr 变量作 N，合法
        for (std::size_t i = 0; i < sensors.size(); ++i) {
            sensors[i] = 24.5 + static_cast<double>(i) * 0.1;  // 填充模拟温度
        }
        std::cout << "    FixedArray<double, 8> size=" << sensors.size()
                  << "，第 3 路传感器温度 = " << sensors[2] << " ℃\n";

        // 模板 + 继承配合：CountingStack 在 Stack 之上叠加统计能力
        CountingStack<int> cs;               // 计数栈
        cs.push(10);                         // 第 1 次压栈
        cs.push(20);                         // 第 2 次压栈
        cs.push(30);                         // 第 3 次压栈
        std::cout << "    CountingStack 栈顶 = " << cs.top()
                  << "，累计压栈 " << cs.pushCount() << " 次\n";
    }
    std::cout << "\n===== 小结：iostream 虚基类案例 =====\n";
    std::cout << "std::basic_ios 被 basic_istream/basic_ostream 虚继承，\n"
                 "std::iostream 再继承两者——格式状态只有一份（见上方代码注释）。\n";
    return 0;   // 返回 0 表示程序正常结束
}

// ============================================================================
// 运行结果与解析（真实编译运行输出，逐行解析）
// 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 02_多重继承与模板类.cpp
//           -o /tmp/02_多重继承与模板类.bin   （零警告通过）
// 运行命令：/tmp/02_多重继承与模板类.bin
// ----------------------------------------------------------------------------
// ===== 演示1：多重继承语法与构造顺序 =====
//   [MusicPlayer] 构造, 曲目: 成都
//   [Radio] 构造, 频率: 105.1 MHz
//   [CarMedia] 构造完成（播放器 + 收音机二合一）
//   [MusicPlayer] 播放: 成都
//   [Radio] 调谐到 FM 105.1 MHz
//   [CarMedia] 析构
//   [Radio] 析构
//   [MusicPlayer] 析构
// ===== 演示2：菱形继承的两大问题 =====
//     [Person] 构造: 李明
//     [Student] 构造
//     [Person] 构造: 李明
//     [Worker] 构造
//     [TeachingAssistant] 构造（菱形：Person 有两份）
//     [TeachingAssistant] 通过 Student 子对象读姓名: 李明
//     [Student] 上课中
//     [Worker] 上班中
//     sizeof(TeachingAssistant) = 64 字节（含两份 std::string）
//     [TeachingAssistant] 析构
//     [Worker] 析构
//     [Person] 析构: 李明
//     [Student] 析构
//     [Person] 析构: 李明
// ===== 演示3：虚基类解决菱形问题 =====
//     [Person] 构造: 李明
//     [VStudent] 构造
//     [VWorker] 构造
//     [VTeachingAssistant] 构造（虚基类：Person 只有一份）
//     [VTeachingAssistant] 直接读姓名: 李明
//     [VStudent] 上课中
//     [VWorker] 上班中
//     sizeof(VTeachingAssistant) = 48 字节（一份 std::string + 两个虚基类指针）
//     → 虚继承消除了 Person 的重复副本
//     [VTeachingAssistant] 析构
//     [VWorker] 析构
//     [VStudent] 析构
//     [Person] 析构: 李明
// ===== 演示4：类模板 Stack<T> 与非类型模板参数 =====
//     压入第 1 个后: size=1, capacity=1（容量翻倍）
//     压入第 2 个后: size=2, capacity=2（容量翻倍）
//     压入第 3 个后: size=3, capacity=4（容量翻倍）
//     压入第 5 个后: size=5, capacity=8（容量翻倍）
//     压入第 9 个后: size=9, capacity=16（容量翻倍）
//     压入第 17 个后: size=17, capacity=32（容量翻倍）
//     栈顶 top() = 32，压入 32 个后 size=32（LIFO 验证）
//     Stack<std::string> 栈顶 = ERROR
//     FixedArray<double, 8> size=8，第 3 路传感器温度 = 24.7 ℃
//     CountingStack 栈顶 = 30，累计压栈 3 次
// ===== 小结：iostream 虚基类案例 =====
// std::basic_ios 被 basic_istream/basic_ostream 虚继承，
// std::iostream 再继承两者——格式状态只有一份（见上方代码注释）。
// ----------------------------------------------------------------------------
// 输出逐行解析：
//   [多重继承构造顺序] 演示1 第 1~3 行：按基类【声明顺序】构造（MusicPlayer
//     先、Radio 后），最后才构造派生类自身；第 6~8 行析构完全逆序
//     （CarMedia → Radio → MusicPlayer）。两个基类的接口 play()/tune()
//     在派生类对象上都能直接调用——这就是"二合一"的语法基础。
//   [菱形问题1：祖先复制两份] 演示2 前 4 行：Person 被构造了【两次】
//     （Student 与 Worker 各一份），姓名"李明"存在两个互不相干的副本；
//     末尾析构同样出现两次 [Person] 析构。sizeof(TeachingAssistant)=64
//     字节 = 2 × sizeof(std::string)=32（本机 libstdc++ 实测），内存翻倍。
//     若两份姓名被改成不同值，同一对象将出现"两个名字"的数据不一致。
//   [菱形问题2：二义性] 演示2 第 6 行：访问姓名必须写 Student::name()，
//     直接写 ta.name() 编译报错（error: request for member 'name' is
//     ambiguous）——编译器无法判断该走哪一份 Person。
//   [虚基类解决菱形] 演示3 第 1 行：Person 只构造【一次】，且由最派生类
//     VTeachingAssistant 初始化（所以 Person 最先、VStudent/VWorker 随后）；
//     report() 直接调 name() 无需限定。sizeof(VTeachingAssistant)=48
//     字节 = 一份 std::string(32) + 两个虚基类指针(2×8)，比菱形版 64 字节
//     还省 16 字节——本例实测虚继承同时消除了二义性与重复副本。
//   [iostream 真实案例] std::basic_ios 正是被 basic_istream/basic_ostream
//     虚继承（cppreference 继承图），std::iostream 再同时继承两者；否则
//     输入输出流会各带一份格式状态，std::cin/std::cout 的状态无法统一。
//   [模板复用] 演示4 容量序列 1→2→4→8→16→32 是 libstdc++ 15.2 的真实
//     扩容策略（每次翻倍，均摊 O(1) 压栈）；top()=32 印证栈的 LIFO 语义。
//     Stack<std::string> 说明同一模板可复用任意元素类型；FixedArray 的
//     8 是【非类型模板参数】（编译期常量），size()=8 无需运行时存储；
//     CountingStack 演示模板+继承叠加能力（压栈 3 次计数 3、栈顶 30）。
// ============================================================================
