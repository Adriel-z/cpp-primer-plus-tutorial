# 14 代码重用 —— 组合、私有/保护继承、多重继承、类模板

## 1. 知识点定位

- **对应章节**：《C++ Primer Plus（第6版）》**第 14 章「C++中的代码重用」**
- **在全书叙事中的位置**：本书的代码重用故事分三步——第 13 章用**公有继承**实现"is-a"（类继承），第 14 章继续回答"除了继承，还能怎么复用代码？"，引出四条新路：**组合**（has-a）、**私有/保护继承**、**多重继承**、**类模板**。它是对象特性（第 10~13 章）的收尾章，也是第 16 章 STL（vector、string 等类模板大爆发）的**前置知识**——不懂类模板就看不懂 STL 容器的定义。
- **从哪来**：第 13 章公有继承（`class D : public B`、虚函数、多态）。
- **到哪去**：第 16 章 STL 容器全部是类模板实例化（`std::vector<int>` 就是 `vector<T>` 的实例）；第 18 章 C++11/14/17 的新特性（变参模板、折叠表达式）也建立在模板语法之上。

## 2. 本章叙事地图（按书顺序）

```
第 13 章: 公有继承（is-a）───┐
                            ├──→ 第 14 章四条代码重用之路 ──→ 第 16 章 STL
组合（has-a）→ 私有/保护继承 → 多重继承（菱形！虚基类！）→ 类模板
```

书里这条线的逻辑是递进的：

1. **组合**：最简单直接的复用——"汽车有一个发动机"，把现成类当成员用。
2. **私有/保护继承**：换一种复用姿势——"用另一个类的能力，但不暴露它的接口"。
3. **多重继承**：一个类同时继承多个类，引出菱形继承问题，再用**虚基类**化解。
4. **类模板**：终极代码重用——不再针对某个类型写类，而是针对"任意类型"写类，由编译器按需生成。

> 🎯 **重点难点**：菱形继承问题与虚基类。几乎所有 C++ 面试的继承题都会从这里出。

## 3. 核心概念讲解

### 3.1 组合（has-a）：把对象当零件

**提出问题**：第 13 章的公有继承表达"is-a"（学生*是一种*人）。但现实中更多关系是"**has-a**"（汽车*有一个*发动机、订单*有一个*客户）。强行用继承表达 has-a 会造出荒谬的代码（`class Car : public Engine` 意味着"汽车是一种发动机"）。

**解法**：把现成类作为**成员对象**放进新类。见 `01_组合与私有继承.cpp` 演示 1：

```cpp
class Car {
private:
    Engine engine_;   // 成员对象：Car has-a Engine
    Gps    gps_;      // 成员对象：Car has-a Gps
public:
    Car(...) : engine_(...), gps_(...) { ... }  // 初始化列表构造成员
};
```

**两个必须记住的规则**（例程实测验证）：

1. **成员对象在初始化列表中构造，构造顺序 = 声明顺序**（与初始化列表书写顺序无关，写反了编译器报 `-Wreorder` 警告）。
2. **构造顺序：先成员、后自身；析构顺序完全相反**。例程真实输出：

```
[Engine] 构造: EA888 Gen3 2.0T 220 HP     ← 成员1 先构造
[Gps] 构造: 跟踪 12 颗卫星                 ← 成员2 后构造
[Car] 构造完成: 迈腾 380TSI 整车下线       ← 自身最后构造
...
[Car] 析构: 迈腾 380TSI 报废回收           ← 自身先析构
[Gps] 析构                                 ← 成员按声明逆序析构
[Engine] 析构: EA888 Gen3 2.0T 熄火
```

**为什么是这个顺序**？外层对象可能依赖成员的初始化结果（如 Car 的构造体里要读 engine_ 的马力），所以 C++ 保证成员先就绪；析构反过来的道理相同——先销毁依赖方，成员（被依赖方）最后销毁。

### 3.2 私有继承与保护继承：藏起来的继承

**提出问题**：组合很好，但有时我们需要继承的某些特权——访问基类的 **protected** 成员、**重写基类的虚函数**——组合给不了这些（组合只能调用成员的公有接口）。此时用**私有继承**。

**私有继承** `class D : private B` 的效果：基类所有公有/保护成员在派生类中降为 **private**——对外接口被"藏"起来。例程中的真实场景：库作者实现"只追加日志"类，想复用 `std::vector` 的存储与自动扩容，但**绝不想**暴露 vector 的 `clear()`、`operator[]` 等接口（否则用户能清空日志、随机改写，破坏"日志不可篡改"的语义）：

```cpp
class AppendLog : private std::vector<std::string> {
public:
    using std::vector<std::string>::push_back;  // using 恢复个别成员
    using std::vector<std::string>::size;       // 只开放业务需要的
    // clear()/begin()/operator[] 等仍被藏着，外部调用即编译失败
};
```

**`using` 恢复**：私有继承把全部接口降为私有后，用 `using 基类::成员;` 可以把**个别**成员恢复为公有——"只开一个小门，其余全锁"。

**三种继承方式对比表**（例程演示 3 实测）：

| 继承方式 | 基类 public 成员 → | 基类 protected 成员 → | 派生类→基类隐式转换 | 典型用途 |
|---|---|---|---|---|
| `public` | public | protected | ✅ 允许（多态基础） | is-a 关系 |
| `private` | private | private | ❌ 禁止 | has-a 的实现手段 |
| `protected` | protected | protected | ❌ 禁止 | 介于两者之间 |

> 无论哪种继承，基类的 **private** 成员都不能直接访问——private 不随继承传递。

**组合 vs 私有继承：怎么选？** 行业共识非常明确：

- **C++ Core Guidelines C.45**："If in doubt, use composition rather than inheritance."（拿不准就用组合）
- **Effective C++ Item 32**：优先组合（composition），它是 has-a 的默认表达；私有继承只是"组合的备胎"——仅在需要访问 protected 成员或重写虚函数时才用。

原因：组合关系在头文件里**显式可见**（成员声明一目了然）、耦合低、不引入基类接口泄露与二义性问题；私有继承把基类接口全部"吸进来"再一个个藏，可读性差且容易误用。

### 3.3 多重继承（MI）：一个类，多个父类

**提出问题**：车载多媒体主机"既是播放器又是收音机"，单一继承只能二选一。

**语法**（`02_多重继承与模板类.cpp` 演示 1）：

```cpp
class CarMedia : public MusicPlayer, public Radio { ... };  // 基类列表逗号分隔
```

基类按**声明顺序**构造（先 MusicPlayer 后 Radio），析构逆序。两个基类的接口在派生类上都能直接调用：`media.play()`、`media.tune()`。

### 3.4 菱形继承问题（重点难点）

**提出问题**：助教"既是学生又是员工"，而学生和员工都继承自 Person：

```
        Person
       /      \
   Student    Worker      ← 菱形！
       \      /
  TeachingAssistant
```

此时 **Person 被复制两份**，带来两大问题（例程演示 2 实测）：

**问题 1：祖先数据复制两份 + 内存浪费。** 同一个姓名被初始化进两份互不相干的 Person 子对象。实测：

```
sizeof(TeachingAssistant) = 64 字节（含两份 std::string，每份 32）
```

析构时 Person 也被析构两次。更糟的是，如果两份副本被改成不同值，同一对象会出现"两个名字"——数据不一致。

**问题 2：二义性。** 直接写 `ta.name()` 编译报错：

```
error: request for member 'name' is ambiguous
```

编译器不知道走 Student 那份 Person 还是 Worker 那份。只能写 `Student::name()` 或 `Worker::name()` 手动消歧——治标不治本，副本还是两份。

### 3.5 虚基类：解决菱形（重点难点）

**解法**：中间层用 `virtual` 声明继承：

```cpp
class VStudent : virtual public Person { ... };
class VWorker  : virtual public Person { ... };
class VTeachingAssistant : public VStudent, public VWorker { ... };
```

**两条铁律**：

1. **虚基类只保留一份**，由**最派生类**的初始化列表直接初始化（中间的 VStudent/VWorker 对 Person 的初始化会被忽略）；
2. **虚基类总是最先构造**（在非虚基类之前）。

实测对比（同一编译器、同一机器）：

| 版本 | sizeof | Person 构造次数 | name() 调用 |
|---|---|---|---|
| 菱形（非虚） | 64 字节 | 2 次 | 必须 `Student::name()` |
| 虚继承 | 48 字节 | 1 次 | 直接 `name()` |

> 本例虚继承版比菱形版还**小 16 字节**（一份 std::string 32 字节 + 两个虚基类指针 2×8 = 48）——虚继承不仅消除二义性，还消灭了重复副本。

**真实行业案例：iostream 继承体系**（cppreference 确认的继承图）：

```
basic_ios（虚基类, virtual public）
 ├── basic_istream
 ├── basic_ostream
 └── basic_iostream ← 同时继承 basic_istream 与 basic_ostream
```

`std::cin` 是 `basic_istream`，`std::cout` 是 `basic_ostream`，`std::fstream`/`std::stringstream` 继承 `basic_iostream`。若 `basic_ios` 不是虚基类，输入输出流将各带一份格式化状态（精度/进制/宽度标志），同一个流的读写状态无法共享。**虚基类是 C++ 标准库内部真实使用的技术**，不是课本玩具。此外，Qt 等大型 GUI 框架也大量使用虚继承来处理多重继承中的共享祖先。

### 3.6 类模板：为"任意类型"写类

**提出问题**：手写 `IntStack`、`DoubleStack`、`StringStack`……每种元素类型复制一份代码？不可接受。

**解法**：类模板——把类型本身变成参数（`02_多重继承与模板类.cpp` 演示 4）：

```cpp
template <typename T, typename Container = std::vector<T>>   // 类型参数 + 默认参数
class Stack {
private:
    Container data_;   // 组合：Stack has-a Container<T>
public:
    void push(const T& v) { data_.push_back(v); }
    ...
};
```

使用：`Stack<int> s;`、`Stack<std::string> logs;`——编译器为每个用到的 `T` **生成一份专属代码**（隐式实例化），类型安全在编译期检查。

**三个进阶知识点**：

1. **默认模板参数**：`typename Container = std::vector<T>`——只写一个参数时第二个自动取默认值，这是 STL 的惯用设计（如 `std::stack<T, Container=deque<T>>`）。
2. **非类型模板参数**：模板参数除了类型还可以是**编译期常量值**。`std::array<T, N>` 的 `N` 就是 `std::size_t` 类型的非类型参数——所以 `std::array<int, 10>` 的 10 必须是编译期确定的（字面量或 `constexpr` 变量），不能是运行时变量。例程实现了自己的 `FixedArray<T, N>` 演示这一点。
3. **显式实例化**：`template class Stack<int>;` 强制编译器现在就生成 `Stack<int>` 的全部成员，用于减少多编译单元重复实例化的编译时间、以及在库中导出特定实例。

**模板与继承/组合的配合**：STL 容器全部是类模板（`vector<T>`、`list<T>`、`map<K,V>`…）；例程中 `Stack<T>` **组合**了 `vector<T>`（模板+组合），`CountingStack<T>` 又**继承**了 `Stack<T>`（模板+继承）叠加计数能力。真实工程里这三种组合方式每天都在用。

## 4. 例程总览表

| 文件 | 演示角度 | 编译运行命令 |
|---|---|---|
| `01_组合与私有继承.cpp` | has-a 组合（构造/析构顺序实测）、私有继承藏接口 + using 恢复、三种继承可见性对比、组合优先准则 | `g++ -std=c++17 -Wall -Wextra -pedantic 01_组合与私有继承.cpp -o /tmp/01_组合与私有继承.bin && /tmp/01_组合与私有继承.bin` |
| `02_多重继承与模板类.cpp` | 多重继承语法、菱形继承两大问题、虚基类解决（sizeof 实测对比）、类模板 Stack<T>/FixedArray<T,N>/显式实例化、模板+继承+组合配合 | `g++ -std=c++17 -Wall -Wextra -pedantic 02_多重继承与模板类.cpp -o /tmp/02_多重继承与模板类.bin && /tmp/02_多重继承与模板类.bin` |

> 环境：g++ 15.2（Ubuntu 26.04，x86-64），两个例程均 **-Wall -Wextra -pedantic 零警告通过**，无需交互输入。

## 5. 例程一详细解读：`01_组合与私有继承.cpp`

### 程序逻辑

四段演示：①组合构造/析构顺序（Car 含 Engine + Gps）→ ②私有继承藏接口（AppendLog 私有继承 vector，using 恢复 push_back/size）→ ③保护/私有继承可见性 → ④组合优先准则输出。

### 关键行解释

```cpp
Car(const std::string& brand, const std::string& engType, int hp)
    : brand_(brand), engine_(engType, hp), gps_(12) { ... }
```

- 成员对象在**初始化列表**里构造（`engine_(engType, hp)` 调用 Engine 的带参构造）；
- 即使把列表写成 `gps_(12), engine_(...)`，实际构造仍是 engine_ 先——顺序由**声明顺序**决定（`-Wreorder` 警告的来源）。

```cpp
using std::vector<std::string>::push_back;   // 恢复被私有化隐藏的成员
```

- 私有继承把基类全部成员降为私有，`using` 声明把个别成员提回公有——"只开小门"。

### 真实运行输出逐行解析

```
===== 演示1：组合（has-a）与构造/析构顺序 =====
    [Engine] 构造: EA888 Gen3 2.0T 220 HP     ← 成员1 先构造（声明在前）
    [Gps] 构造: 跟踪 12 颗卫星                 ← 成员2 后构造（声明在后）
  [Car] 构造完成: 迈腾 380TSI 整车下线       ← 所有成员就绪后自身才构造
  [Car] 迈腾 380TSI 准备出发
    [Engine] EA888 Gen3 2.0T 点火成功...     ← 组合的"消息转发"：外层委托成员干活
  [Car] 巡航中，发动机马力: 220 HP           ← 外层通过成员公有接口取数
  [Car] 析构: 迈腾 380TSI 报废回收           ← 自身先析构
    [Gps] 析构                               ← 成员按声明逆序析构
    [Engine] 析构: EA888 Gen3 2.0T 熄火      ← 最后析构声明最前的成员
===== 演示2：私有继承 + using 恢复接口 =====
日志条数 = 3，平均长度 = 14.3333 字节       ← (16+13+14)/3=14.3333，与手算一致
===== 演示3：保护继承内部可访问 =====
ProtectedDerived.readData() = 1              ← 保护继承：内部能读基类 protected 成员
PrivateDerived.readData()   = 1              ← 私有继承：内部同样能读
===== 演示4：组合 vs 私有继承 选择建议 =====
C++ Core Guidelines（C.45）与 Effective C++ Item 32 一致推荐：优先组合...
```

**每个数字印证什么**：构造/析构输出的顺序印证 C++ 的构造/析构保证；`14.3333` 印证 `avgLen()` 遍历私有继承来的数据计算正确；演示 3 的两个 `1` 印证保护/私有继承下派生类内部都能访问基类 protected 成员（区别只在类外）；演示 4 是行业准则原文。

## 6. 例程二详细解读：`02_多重继承与模板类.cpp`

### 程序逻辑

四段演示：①多重继承（CarMedia = MusicPlayer + Radio）→ ②菱形继承（TeachingAssistant，故意留问题）→ ③虚基类版（VTeachingAssistant）→ ④类模板（Stack<T>、FixedArray<T,N>、CountingStack<T>）。用 `sizeof` 实测对比菱形与虚继承的内存差异。

### 关键行解释

```cpp
class VTeachingAssistant : public VStudent, public VWorker {
    VTeachingAssistant(const std::string& n)
        : Person(n), VStudent(n), VWorker(n) { ... }   // 虚基类由最派生类初始化
};
```

- `Person(n)` 必须写在这里：虚基类的构造权归**最派生类**，且总是最先执行。

```cpp
template <typename T, std::size_t N>    // N 是非类型模板参数（编译期常量）
class FixedArray { T data_[N]; ... };
```

- `N` 像 `std::array<T, N>` 的 N 一样：值是编译期常量，`data_[N]` 直接在栈上开数组。

```cpp
template class Stack<int>;              // 显式实例化：立即生成 Stack<int> 全部成员
```

### 真实运行输出逐行解析（关键段落）

```
===== 演示2：菱形继承的两大问题 =====
    [Person] 构造: 李明          ← Person 第 1 次构造（Student 的副本）
    [Student] 构造
    [Person] 构造: 李明          ← Person 第 2 次构造（Worker 的副本）！
    [Worker] 构造
    [TeachingAssistant] 构造（菱形：Person 有两份）
    ...
    sizeof(TeachingAssistant) = 64 字节（含两份 std::string）  ← 2×32 实测
    ...
    [Person] 析构: 李明          ← 析构时 Person 也被销毁两次
    ...
===== 演示3：虚基类解决菱形问题 =====
    [Person] 构造: 李明          ← Person 只构造 1 次
    [VStudent] 构造
    [VWorker] 构造
    [VTeachingAssistant] 构造（虚基类：Person 只有一份）
    [VTeachingAssistant] 直接读姓名: 李明     ← 无需 Student:: 限定
    ...
    sizeof(VTeachingAssistant) = 48 字节      ← 32 + 2×8(vptr) = 48 实测
===== 演示4：类模板 =====
    压入第 1 个后: size=1, capacity=1     ← vector 容量翻倍增长
    压入第 2 个后: size=2, capacity=2     ← 1→2→4→8→16→32
    压入第 3 个后: size=3, capacity=4
    ...
    栈顶 top() = 32                       ← LIFO：最后压入的最先出
    FixedArray<double, 8> size=8，第 3 路传感器温度 = 24.7 ℃   ← 24.5+2×0.1
    CountingStack 栈顶 = 30，累计压栈 3 次  ← 模板+继承叠加计数能力
```

**每个数字印证什么**：`Person` 构造两次 vs 一次——菱形 vs 虚基类的直接证据；`64` vs `48` 字节——重复副本被消除的实测；容量序列 `1,2,4,8,16,32`——libstdc++ 15.2 的真实扩容策略（每次翻倍，保证均摊 O(1) 压栈）；`top()=32`——栈的 LIFO 语义；`24.7 = 24.5 + 2×0.1`——非类型模板参数数组的下标访问正确。

## 7. 用法与注意事项

1. **has-a 默认用组合**，不要用公有继承表达"拥有"关系——那是把 is-a 和 has-a 混为一谈，是新手最常见的错误。
2. **私有继承后记得 `using`**：藏起来的接口要用 `using 基类::成员;` 逐个恢复；只开放业务语义需要的接口（如只读日志只开 push_back/size）。
3. **虚基类初始化规则**：虚基类必须由**最派生类**初始化；中间层写了对虚基类的初始化会被静默忽略——别在中间层写依赖虚基类状态的逻辑，否则容易踩"我以为初始化了其实没有"的坑。
4. **菱形继承尽量回避**：虚基类能解决二义性，但会引入虚基类指针（vptr）开销和更复杂的构造语义。工程上**优先用组合重构掉菱形**（如"助教"改为"学生 + 员工角色对象"），多重继承保持"少而直"。
5. **非类型模板参数必须是编译期常量**：`std::array<int, n>` 的 `n` 不能是运行时变量；需要运行时长度就用 `std::vector`。
6. **模板定义放头文件**：类模板的成员函数必须在使用点可见（隐式实例化需要完整定义），所以模板不能像普通类那样"声明放 .h、实现放 .cpp"（除非显式实例化）。
7. **`-Wall -Wextra -pedantic` 是底线**：本项目两个例程均在此三选项下零警告通过；`//` 注释中不要用反斜杠画图（GCC 会报 `-Wcomment`）。

## 8. 面试与工程实战要点

**常考面试题**：

1. **组合和继承怎么选？** 答：is-a 用公有继承，has-a 用组合；组合优先（C.45 / Effective C++ Item 32），私有继承只在需要 protected 成员或重写虚函数时用。
2. **私有继承和组合的区别？** 答：私有继承能访问基类 protected 成员、能重写虚函数、能利用空基类优化（EBO）；代价是接口泄露风险与耦合；组合则接口干净、关系显式可见。
3. **什么是菱形继承？两个问题是什么？** 答：两个基类继承同一祖先导致①祖先数据复制两份（内存浪费+数据不一致）②祖先成员访问二义性。
4. **虚基类怎么解决？** 答：中间层 `virtual` 继承声明"共享一份"，由最派生类初始化、最先构造；标准库 iostream 体系就是真实案例。
5. **`std::array<int, 10>` 的 10 是什么？** 答：非类型模板参数（`std::size_t`），编译期常量，所以 array 是定长栈上容器、无堆分配。
6. **类模板的显式实例化有什么用？** 答：提前生成特定实例、减少多编译单元重复编译、库导出接口。
7. **模板成员函数为什么不能分离编译？** 答：隐式实例化需要完整定义在使用点可见；想分离就显式实例化。

**工程实战要点**：

- STL 容器是"模板+组合"的活教材：`std::stack<T>` 组合 `deque<T>`，`std::string` 组合字符缓冲。
- 只读/受限接口类（日志、审计、白名单）用"私有继承 + using"或组合+转发函数实现，保证接口最小化。
- 涉及多重继承的大型框架（GUI、游戏引擎）里，虚基类负责"共享祖先状态"，但能用组合就不要叠继承。

## 9. 用到的真实行业数据清单

| 数据/事实 | 来源 |
|---|---|
| 大众 EA888 Gen3 2.0T：162 kW（220 马力）/ 350 N·m | 迈腾 380TSI 工信部备案参数 |
| FM 广播频段 87.5~108 MHz；成都 105.1 MHz 调频台 | 中国 FM 频段标准/实际电台 |
| GPS 同时可见卫星一般 8~12 颗 | 卫星导航常识 |
| `std::basic_ios` 被 `basic_istream`/`basic_ostream` 虚继承 | cppreference 继承图（真实标准库实现） |
| `std::array<T, N>` 的 N 是 `std::size_t` 非类型模板参数 | C++ 标准/ cppreference |
| `std::vector` 扩容：libstdc++ 15.2 实测容量 1→2→4→8→16→32（翻倍） | 本次运行实测输出 |
| `sizeof(std::string)` = 32 字节（x86-64 libstdc++） | 本次运行实测输出 |
| 菱形 64 字节 vs 虚继承 48 字节（本例） | 本次运行实测输出 |
| C++ Core Guidelines C.45：组合优先 | isocpp.github.io/CppCoreGuidelines |
| Effective C++ Item 32：composition 优先于继承 | Scott Meyers《Effective C++》 |
