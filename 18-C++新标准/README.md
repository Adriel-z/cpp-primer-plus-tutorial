# 18 · C++ 新标准（现代 C++：C++11 → C++17）

> 位置：《C++ Primer Plus（第6版）》**第 18 章《探讨 C++ 新标准》**—— 全书的**"现代化收尾"**。
> 前置：第 12 章《类和动态内存分配》（手工 new/delete 之痛）→ 第 16 章《string 类与标准模板库》（容器与算法）。
> 后续衔接：`99-常见陷阱技巧与优化`（全项目收尾）。

---

## 一、为什么这一章是"收尾"：现代 C++ 就是行业现状

### 1. C++11 是"C++ 的第二次诞生"

C++98 是第一个国际标准（1998），但此后 13 年标准几乎没动，C++ 被戏称"老古董语言"。
2011 年 C++11 发布，Bjarne Stroustrup 自己说：**"C++11 feels like a new language"（C++11 用起来像一门新语言）**。
此后标准进入三年一版的节奏：C++14（2014）→ C++17（2017）→ C++20（2020）→ C++23（2023）→ C++26 开发中。

**真实行业数据**：现代 C++（C++11 及以后）已经是工业界的默认写法——

- Chromium、LLVM/Clang、MySQL、Qt、Unreal 引擎等重量级项目全部使用现代 C++；
- **C++ Core Guidelines**（Bjarne Stroustrup 与 Herb Sutter 2015 年发起，isocpp.github.io/CppCoreGuidelines）给出权威规范，Google、Microsoft、Bloomberg 等公司都参与并落地；
- C++ 在 TIOBE 指数长期位居前五（2020 年代多次进入前三），是少有的"30 年还在涨"的语言。

### 2. 本书的叙事如何走到这里

从第 12 章开始，你一直在跟"手工内存管理"搏斗：`new` 了必须 `delete`，忘了就泄漏，删早了就悬垂，删两次就崩溃。
第 16 章你学会了用 STL 容器（vector/string 帮你管理内存），但函数传参、工厂函数、回调函数仍然处处是坑。

第 18 章一次性给出四个治本方案，本书的叙事主线是：

| 主线 | 解决什么痛点 | 例程 |
|---|---|---|
| ① C++11 核心语言特性 | 类型名冗长、初始化不安全、NULL 不类型安全 | `01_auto与初始化.cpp` |
| ② 智能指针 | 手工 new/delete 的泄漏/悬垂/双重释放 | `02_智能指针.cpp` |
| ③ lambda 与算法 | 函数指针写回调又长又别扭 | `03_lambda与算法.cpp` |
| ④ 移动语义与并发 | 传大对象性能差；多核时代不会并发 | `04_移动语义与并发.cpp` |

（第 18 章还讲了 constexpr、可变参数模板、类的新功能等，本文件夹聚焦上述四条主线，其余留待读者按书自学。）

---

## 二、主线一：C++11 核心语言特性（例程 01）

### 1. auto：让编译器替你写类型

```cpp
auto x = 42;                    // x 是 int
auto name = std::string("hi");  // name 是 std::string
```

**两条铁律**（C++ Core Guidelines **ES.11**: *Use auto to avoid redundant repetition of type names*）：

- **必须初始化**：没有初始化器就无从推导。`auto y;` 直接编译错误（例程 01 注释里有 g++ 15.2 的真实报错原文）。
- **推导丢弃引用与顶层 const**：`const int ci = 100; auto a = ci;` 推导出的 `a` 是**普通 int**（const 被丢掉）。要保留就显式写：
  - `auto& ra = ci;` → `ra` 是 `const int&`（const 保留）；
  - `const auto& cra = ci;` → 最保险：无论右侧是什么，都得到只读引用、零拷贝。

例程 01 用 `std::is_const_v<decltype(...)>` 在运行时打印出这些事实：`a` 不是 const、`ra` 是 const 引用。迭代器场景最典型——`std::map<std::string,int>::const_iterator` 这种 40 多个字符的类型名，一个 `auto` 搞定，两者完全等价（例程实测 `it0 == it1` 为 true）。

### 2. 列表初始化 {}：拒绝窄化转换

```cpp
int n{42};          // 推荐写法
int zero{};         // 零初始化
double d = 3.14159;
// int bad{d};      // 编译错误：double → int 是窄化转换（narrowing）
```

C++ Core Guidelines **ES.23**: *Prefer the {} initializer syntax*。`{}` 会拒绝"精度有损的隐式转换"——`int bad{d}` 被 g++ 直接报 `error: narrowing conversion of 'd' from 'double' to 'int'`；而老式 `int legacy = d;` 静默把 3.14159 截断成 3（例程 01 实测输出）。想显式截断就用 `static_cast`，把意图写出来。

**高频陷阱**：`std::vector<int> v1{5};` 是 **1 个元素、值 5**（元素列表）；`std::vector<int> v2(5);` 是 **5 个元素、全 0**（数量）。`{}` 与 `()` 语义不同，例程 01 实测输出：`v1` 元素个数 1、`v2` 元素个数 5。

### 3. nullptr：类型安全的空指针

C++ Core Guidelines **ES.47**: *Use nullptr rather than 0 or NULL*。

NULL 的本质是整数 0（g++ 里是 `__null`）。例程 01 实测：`int zero2 = NULL;` **居然能编译**（还触发 `-Wconversion-null` 警告，这个警告被故意保留当教学证据）；在有 `which(int)` 和 `which(void*)` 两个重载时，`which(NULL)` 报 `error: call of overloaded 'which(NULL)' is ambiguous`（编译歧义），而 `which(nullptr)` 精准匹配指针版本。**空指针就是空指针，别跟整数混为一谈。**

### 4. 结构化绑定（C++17）：一次解包

```cpp
std::pair<int, std::string> kv{7, "seven"};
auto [num, word] = kv;          // num = 7, word = "seven"

for (const auto& [key, score] : scores) { ... }   // 遍历 map 三件套
```

例程 01 实测：pair 解包、数组解包、map 遍历三连。从此遍历关联容器再也不写 `it->first / it->second`。

### 5. 范围 for + auto

- `const auto&`：只读 + 零拷贝，**默认选择**；
- `auto&`：引用，能改容器元素本体（例程 01 实测：`lang += " ✅"` 直接改进了容器）；
- `auto`：拷贝副本（字符串会深拷贝，慎用）。

### 6. using 类型别名：typedef 的现代替代

```cpp
using IntVec = std::vector<int>;        // C++11 风格，类型名在左边
template <typename T> using Vec = std::vector<T>;  // 别名模板：typedef 做不到
```

例程 01 实测：`Vec<double>` 正常实例化——这是 typedef 无法表达的能力。

---

## 三、主线二：智能指针——第 12 章之痛的治本方案（例程 02）

### 1. 先回顾第 12 章的三大痛点

| 痛点 | 后果 |
|---|---|
| `new` 了忘了 `delete` | 内存泄漏，长期服务被 OOM Killer 杀死 |
| `delete` 后还留着指针 | 悬垂指针，解引用是未定义行为 |
| 同一块内存 `delete` 两次 | double free，glibc 直接 SIGABRT |

治本方案就是 **RAII**（Resource Acquisition Is Initialization）：**资源生命周期绑定对象生命周期**——对象构造时获取资源，对象析构时自动释放。智能指针就是把"裸指针 + 释放逻辑"包进类里。

### 2. unique_ptr：独占所有权

- 同一时刻只有**一个** owner；**不可拷贝、可移动**（`std::move` 后源指针自动置空，例程 02 实测）；
- 移动后原指针为空，保证"同一块内存只有一个主人"；
- **自定义删除器**：`std::unique_ptr<std::FILE, decltype(&closeFile)>` 用 RAII 管理 C 库资源——fopen 的 FILE* 在析构时自动 fclose，中途 return/抛异常都不会漏关（例程 02 实测）；
- **工厂函数直接返回 unique_ptr**：所有权从函数转移到调用者，清晰无歧义（真实场景）。

C++ Core Guidelines **R.21**: *Prefer unique_ptr over shared_ptr unless you need to share ownership*——**能用 unique_ptr 就别用 shared_ptr**。

### 3. shared_ptr：引用计数

- 多个 shared_ptr 共享所有权，**use_count()** 实时显示引用数（例程 02 实测：1 → 拷贝两次 3 → reset 一次 2）；
- **真实大小**：x86-64 上 `sizeof(unique_ptr<int>) = 8`、`sizeof(shared_ptr<int>) = 16`——shared_ptr 是两个指针（对象指针 + 控制块指针）；
- **控制块开销**：每个对象附带一个控制块，至少含强/弱两个原子引用计数（各 4 字节）+ 虚表指针（8 字节），约 **16 字节起**——这就是常说的"shared_ptr 有约 16 字节控制块开销"；
- **拷贝 vs 移动性能**：拷贝要做两次原子计数操作（++ 和 --），原子操作要锁总线；纯移动（`std::swap` 内部就是指针交换）零原子操作。例程 02 实测：拷贝 5000 万次 1719ms vs 纯移动 800ms（-O0，约 2 倍；开优化后差距更大）。**传参/放容器时优先移动，别复制。**

### 4. weak_ptr：打破循环引用

**shared_ptr 最经典的坑**：两个对象互相持有 shared_ptr，计数互相撑着永不归零 → 内存泄漏。例程 02 实测：两个 Node 互相 `next`，离开作用域后**没有任何析构函数被调用**——泄漏无声无息。

修复：把"子→父"反向指针改成 `weak_ptr`（只观察、不计数）。例程 02 实测：改成 weak_ptr 后两个 `~SafeNode` 都正常执行。**工程铁律：父→子用 shared_ptr，子→父用 weak_ptr**（C++ Core Guidelines **R.24**）。访问 weak_ptr 必须 `lock()` 临时提升为 shared_ptr，失败说明对象已销毁。

**真实场景**：观察者模式。Subject 持有 `std::vector<std::weak_ptr<Observer>>`，观察者销毁后 `lock()` 自动失败、静默跳过——例程 02 实测：Alice 销毁后第二次通知只剩 Bob 收到。

### 5. make_unique / make_shared：异常安全 + 单次分配

- **异常安全**（Scott Meyers《Effective Modern C++》Item 21）：`f(std::shared_ptr<X>(new X), g())` 里，new 出来的裸指针要等 shared_ptr 构造完成才有人接管；若 `g()` 先抛异常，新对象无人接管 → 泄漏。而 `f(std::make_shared<X>(), g())` 无论求值顺序如何都安全（例程 02 用 alive 计数器演示，注释里解释了 g++ 从右往左求值所以这次没触发，但绝不能赌）；
- **单次分配**：`make_shared` 把对象 + 控制块放进同一次堆分配；`shared_ptr<T>(new T)` 是两次分配。

C++ Core Guidelines **R.11**: *Avoid calling new and delete explicitly*——现代 C++ 代码里几乎不出现裸 new。

---

## 四、主线三：lambda 与算法（例程 03）

### 1. 从函数指针到 lambda：回调的三次进化

| 阶段 | 写法 | 问题 |
|---|---|---|
| 函数指针（第 7 章） | `int (*fp)(int,int) = add;` | 逻辑必须写成独立函数，还得想名字 |
| 函数对象 | 重载 `operator()` 的类 | 类定义繁琐 |
| **lambda（C++11）** | `[](int a, int b){ return a+b; }` | 就地定义、就地使用、能捕获状态 |

### 2. 语法与捕获

```cpp
[捕获列表](参数列表) -> 返回类型 { 函数体 }   // 返回类型可省略（自动推导）
```

- `[base]` 值捕获：拍快照，lambda 里改的是副本（例程 03 实测：外部 base 纹丝不动）；
- `[&base]` 引用捕获：牵线，能改外部变量本体（实测 base 10→15）；**注意**：引用捕获的 lambda 存活期超过变量就悬挂；
- `[this]`：成员函数里访问成员变量（实测累加器 total）；
- `mutable`：让值捕获的副本可修改（实测计数 2、3，外部 n 仍是 1）；
- **初始化捕获**（C++14）：`[msg = std::move(owner)]` 把大对象**移进** lambda，零拷贝（实测 owner 被移走后长度为 0）；
- **泛型 lambda**（C++14）：参数写 `auto`，一个 lambda 通吃 int/double/string（实测三连）。

### 3. lambda 做谓词：真实业务场景

例程 03 的四个真实场景，全部"逻辑内联在调用处、不再写独立比较函数"：

- `std::sort(staff, [](a,b){ return a.age < b.age; })` 按年龄排序员工（实测输出：赵六25 → 李四29 → 张三34 → 王五41）；
- 换个 lambda `a.salary > b.salary` 就按工资降序；
- `find_if` 找第一个年龄≥30 的员工（注意结果依赖当前排序状态，实测找到的是王五）；
- `count_if` 统计工资 > 10000 的人数（实测 2 人）；
- `for_each` + 值捕获 `[budget]` 按价格筛选商品（实测预算 200 元内：鼠标 89、U盘 59）。

### 4. std::function：可调用对象的"容器"

```cpp
std::function<int(int,int)> f = add;                 // 装普通函数
std::function<int(int,int)> f = [](int a,int b){...}; // 装无捕获 lambda
std::function<int(int)> f = [factor](int x){...};     // 装有捕获 lambda（状态被保存）
```

**真实场景**：操作分发表——`std::map<char, std::function<int(int,int)>>` 存 lambda，命令模式/按键绑定/插件注册表全是这个套路（例程 03 实测 `6+2=8、6*2=12`）。

### 5. 与函数指针的关键区别

- **无捕获 lambda** 可转函数指针（编译器自动生成普通函数，实测 `fp2(5,6)=11`）；
- **有捕获的 lambda 不能转函数指针**——捕获的状态是 lambda 对象的成员，函数指针只有一个地址装不下。g++ 15.2 实测报错：`error: cannot convert 'main()::<lambda(int)>' to 'int (*)(int)'`。需要"带状态的函数"就用 `std::function`。

---

## 五、主线四：移动语义与并发（例程 04）

### 1. 右值引用 &&：给临时值"起名"

- 左值引用 `int&` 只能绑定有名字的变量；**右值引用 `int&&` 专门绑定临时值**（`int&& rref = 5;` 合法，例程实测）；
- 函数重载能区分"传左值"还是"传右值"——移动操作的语言基础。

### 2. std::move 的真相：只是转换，不搬东西

例程 04 用打印状态的方式给出铁证：

```
移动前 s = "hello, world"，长度 12
std::move(s) 之后（还没真正移动），s = "hello, world"，长度 12 —— 内容原封不动！
移动构造后 t = "hello, world"，长度 12
移动后 s 长度 = 0
```

**`std::move(x)` 只是把 x 转成右值引用**（一个类型转换），不搬任何数据；真正搬数据的是**移动构造函数**（`std::string t = std::move(s)` 那一行）。被移走的对象处于"有效但未指定"状态，通常为空。

### 3. 移动构造/移动赋值：把 O(n) 变成 O(1)

例程 04 手写了一个持有 50MB 堆缓冲区的 `CharBuffer`，完整实现"三五大法则"（析构 + 拷贝构造/赋值 + 移动构造/赋值）。移动构造的本质就两行：**偷指针 + 源对象置空**（防止双重释放）。实测：

```
拷贝构造耗时 171719 微秒（把 50MB 逐字节复制一遍）
移动构造耗时不足 1 微秒（几乎零成本）
```

相差约 **17 万倍**。这就是为什么 `std::string`/`std::vector` 传临时值、按值返回时几乎零成本——标准库容器早就实现了移动。移动赋值同理：先释放自己的旧资源，再偷对方的（实测 `target.size` 从 1 变 50000000，`moved.size` 归 0，无泄漏无双重释放）。

### 4. 并发入门：多核时代的基本功

**真实数据**：单核性能自 2005 年前后触顶（Intel 转向双核/多核），此后程序要快只能并行。`std::thread::hardware_concurrency()` 返回本机逻辑核数——例程 04 在本机实测 **8 个逻辑核**。

三件套：

- **std::thread**：构造即启动线程；`join()` 等待线程结束（不 join 也不 detach，main 退出会 `std::terminate`）；`detach()` 分离（慎用——分离线程访问已销毁的栈变量是未定义行为）；
- **std::mutex + lock_guard**：互斥锁保证同一时刻只有一个线程进临界区。`lock_guard` 是 RAII 锁（C++ Core Guidelines **CP.20**: *Use RAII, never plain lock()/unlock()*）——构造加锁、析构自动解锁，抛异常也不死锁；
- **std::atomic**：原子变量，硬件保证操作不可分割，单变量计数比 mutex 更轻量。

### 5. 数据竞争：亲眼看见错误

例程 04 的对照实验（每个线程对同一 int 做 100 万次 `++`）：

```
理论正确结果：2000000
无锁 ++ 后 counter = 1059214（≠ 2000000 → 数据竞争！丢了 940786 次更新）
mutex 加锁后 safe_counter = 2000000（正确！）
std::atomic 后 atomic_counter = 2000000（正确！）
```

`++` 在机器层面是"读-改-写"三步，两线程交错时后写覆盖先写 → 丢更新。连跑三次结果分别是 1059214 / 1277428 / 1057222——**结果不确定本身就是 bug 的信号**。加锁与 atomic 都得到精确的 2000000。

---

## 六、例程总览表

| 文件 | 演示角度 | 编译运行命令 |
|---|---|---|
| `01_auto与初始化.cpp` | auto 推导规则、{} 防窄化、nullptr、结构化绑定、范围 for、using 别名 | `g++ -std=c++17 -Wall -Wextra -pedantic 01_auto与初始化.cpp -o /tmp/a01 && /tmp/a01` |
| `02_智能指针.cpp` | unique_ptr 独占/自定义删除器/工厂、shared_ptr 计数与 16 字节、weak_ptr 破循环引用、make_* 异常安全、观察者模式 | `g++ -std=c++17 -Wall -Wextra -pedantic 02_智能指针.cpp -o /tmp/a02 && /tmp/a02` |
| `03_lambda与算法.cpp` | lambda 语法与捕获、泛型 lambda、sort/find_if/count_if/for_each 真实场景、std::function、函数指针对比 | `g++ -std=c++17 -Wall -Wextra -pedantic 03_lambda与算法.cpp -o /tmp/a03 && /tmp/a03` |
| `04_移动语义与并发.cpp` | 右值引用、std::move 真相、移动构造/赋值实测、std::thread、数据竞争与 mutex/atomic | `g++ -std=c++17 -Wall -Wextra -pedantic 04_移动语义与并发.cpp -o /tmp/a04 && /tmp/a04` |

> 编译环境：Ubuntu 26.04 / g++ 15.2 / x86-64 / C++17。除例程 01 故意保留的 1 个教学警告（`-Wconversion-null`，见该文件注释）外，全部零警告通过；所有程序无交互输入、直接运行完毕退出。

---

## 七、每个例程的详细解读

### 例程 01：`01_auto与初始化.cpp`（6 个知识点，逐段实测）

程序逻辑：按"auto → 列表初始化 → nullptr → 结构化绑定 → 范围 for → using 别名"六个小节推进，每节用运行时输出验证一个知识点，并在注释里给出 g++ 15.2 的真实编译错误原文。

关键输出逐行解析：

```
auto x = 42 → 42（typeid 显示底层类型为 i）          // 'i' = int，auto 推导结果与手写等价
a 是 const 吗？false                                 // auto 丢弃顶层 const（铁律②）
ra 是引用吗？true；去掉引用后是 const 吗？true        // auto& 保留 const
it0 == it1 吗？true                                  // auto 与 40 字符类型名完全等价
int legacy = d; → 3                                  // 老式 = 静默窄化；{} 直接报错拒绝
vector<int> v1{5} → 元素个数 1，元素值 5             // {} 是元素列表 vs () 是数量
int zero2 = NULL; → zero2 = 0                        // NULL 能被塞进 int（附 -Wconversion-null 警告）
which(nullptr) → 被调用的是 which(void*)             // nullptr 精准选指针重载
pair 解包 → num = 7，word = seven                    // 结构化绑定
用 auto& 修改后：C++11 ✅ ...                        // auto& 改的是容器本体
别名模板 Vec<double> 元素数 = 3                      // using 支持模板别名
```

### 例程 02：`02_智能指针.cpp`（6 段，含泄漏演示与性能实测）

程序逻辑：unique_ptr 独占与工厂 → 自定义删除器管理 C 资源 → shared_ptr 计数与 16 字节实测 → 拷贝 vs 移动性能 → 循环引用泄漏演示与 weak_ptr 修复 → make_shared 异常安全 → 观察者模式。

关键输出逐行解析：

```
Gadget(1) 构造 / ~Gadget(1) 析构        // 全程无手写 delete：RAII 自动释放
std::move(g) 后 g 为空？1                // unique_ptr 移动后源指针置空
use_count：1 → 3 → 2                     // 拷贝 +1，reset -1，归零才释放
sizeof(unique_ptr<int>) = 8 / shared_ptr = 16   // 1 指针 vs 2 指针（真实大小）
拷贝 50000000 次 1719 ms vs 纯移动 800 ms        // 原子计数 vs 指针搬运（约 2 倍）
注意！上面没有任何 ~Node 输出            // 循环引用：两个强引用互相撑着 → 泄漏
b->back.use_count() = 1                  // weak_ptr 不增加强计数
~SafeNode(1) / ~SafeNode(2) 被调用       // 改 weak_ptr 后正常释放
捕获异常后 alive = 0                     // 危险写法这次没泄漏是求值顺序侥幸，make_shared 永远安全
[投资者 Bob] 收到价格更新：101            // Alice 销毁后自动跳过（weak_ptr 防悬挂）
```

### 例程 03：`03_lambda与算法.cpp`（6 段，真实业务数据）

程序逻辑：基本语法 → 五种捕获 → 泛型 lambda → 员工/商品四个算法场景 → std::function 分发表 → 函数指针对比。

关键输出逐行解析：

```
值捕获 [base](5) = 15，外部 base 仍为 10       // 值捕获是快照
引用捕获 [&base](5) 后 base = 15               // 引用捕获改外部本体
mutable 值捕获计数：2、3；外部 n 仍为 1        // mutable 只改副本
owner 已被移走，长度为 0                        // 初始化捕获 = 移动进 lambda
addAny(3,4)=7 / (1.5,2.5)=4 / ("C++","17")=C++17  // 泛型 lambda 通吃三种类型
按年龄升序：赵六25→李四29→张三34→王五41        // sort + lambda 谓词
find_if 找到第一个年龄≥30 的员工：王五          // 依赖排序状态（此时按工资降序）
工资 > 10000 的员工有 2 人                     // count_if 统计
预算 200 元内的商品：鼠标 89 元、U盘 59 元     // for_each + 值捕获
操作分发表：6 + 2 = 8，6 * 2 = 12              // map<char, std::function<...>> 命令分发表
无捕获 lambda 可转函数指针 fp2(5, 6) = 11      // 无状态 → 可退化成函数指针
有捕获的 lambda 无法转函数指针                  // 有状态 → 必须 std::function
```

### 例程 04：`04_移动语义与并发.cpp`（5 段，含对照实验）

程序逻辑：右值引用 → std::move 真相 → 手写 CharBuffer 移动实测 → 线程创建/join/detach → 数据竞争三对照（无锁 / mutex / atomic）。

关键输出逐行解析：

```
int&& rref = 5; rref = 5 → 修改 rref 后 = 99    // 右值引用绑定临时值且可写
std::move(s) 之后 s 内容原封不动（长度 12）      // move 只是转换，不搬数据
移动构造后 s 长度 = 0                            // 真正移动发生在构造那一行
拷贝构造耗时 171719 微秒 vs 移动 <1 微秒         // O(n) vs O(1)，约 17 万倍
移动赋值后 target.size = 50000000，moved.size = 0 // 先释放旧资源再偷新资源
hardware_concurrency() = 8                       // 本机真实逻辑核数
无锁 ++ 后 counter = 1059214（丢 940786 次更新） // 数据竞争：读-改-写交错
mutex 加锁后 safe_counter = 2000000（正确！）    // lock_guard RAII 锁
std::atomic 后 atomic_counter = 2000000（正确！）// 硬件原子操作，无锁也正确
```

---

## 八、用法与注意事项（工程实践）

1. **写现代 C++ 的默认习惯**：能用 `auto` 就用；初始化一律 `{}`；空指针写 `nullptr`；动态对象用 `make_unique`/`make_shared`；资源类实现移动构造/赋值；回调写 lambda；多线程共享变量必加锁。
2. **智能指针选择**：独占 → `unique_ptr`（默认）；共享 → `shared_ptr` + `make_shared`；只观察不拥有 → `weak_ptr`。不要用 `auto_ptr`（C++17 已移除）。
3. **shared_ptr 的两个坑**：① 循环引用必须用 weak_ptr 打破；② 每个 shared_ptr 有约 16 字节控制块开销 + 原子计数性能开销，小对象大批量场景慎用（考虑 `std::unique_ptr` 或值语义）。
4. **lambda 捕获注意**：`[&]` 捕获的 lambda 若被存起来（如放进 std::function、传给线程）且存活超过捕获变量，就是悬垂引用；需要独立生命周期用初始化捕获 `[x = std::move(...)]`。
5. **移动后对象**：只能"赋值或销毁"被移走的对象（标准保证它有效但内容未指定），不要读它的值。
6. **并发铁律**：线程要么 join 要么 detach（否则 terminate）；锁用 RAII（lock_guard/unique_lock）；能用 `std::atomic` 就别用锁；共享只读数据不用锁。
7. **编译命令保持一致**：`g++ -std=c++17 -Wall -Wextra -pedantic`，警告就是潜在 bug，零警告再提交。

---

## 九、面试与工程实战要点

**高频面试题**（本文件夹都能回答）：

1. `auto a = ci`（ci 是 const int）推导出什么？—— int，顶层 const 被丢弃；`auto&` 才保留。
2. `{}` 初始化与 `=` 初始化的区别？—— `{}` 拒绝窄化转换，还能零初始化。
3. `NULL` 与 `nullptr` 的区别？—— NULL 是 0（类型不安全、重载歧义），nullptr 是 nullptr_t 类型。
4. `unique_ptr` 为什么不能拷贝？—— 独占所有权语义；移动后源指针置空。
5. `shared_ptr` 的实现要点？—— 对象指针 + 控制块（强/弱两个原子计数）；make_shared 单次分配、异常安全。
6. 循环引用怎么破？—— weak_ptr；父持子用 shared_ptr，子持父用 weak_ptr。
7. 有捕获的 lambda 能转函数指针吗？—— 不能，状态无处安放；用 std::function。
8. `std::move` 做了什么？—— 只是转成右值引用（类型转换），移动发生在移动构造/赋值；被移对象"有效但未指定"。
9. 为什么两个线程 `++` 同一变量会出错？—— 读-改-写三步交错丢更新；用 mutex 或 atomic。
10. `lock_guard` 与手动 `lock()/unlock()` 的区别？—— RAII 自动解锁，异常安全（CP.20）。

**工程实战**：工厂函数返回 `unique_ptr`（所有权明确）；观察者/缓存/回调注册表用 `weak_ptr`（防悬挂）；操作分发表用 `std::function`；日志/统计计数用 `std::atomic`；大对象传参用 `std::move`（或按值 + 移动，如 `std::string` 参数直接传值最省心）。

---

## 十、本章小结：心智模型之变

学完第 18 章，你写 C++ 的心智模型应该发生一次跃迁：

| 旧心智（前 17 章） | 新心智（现代 C++） |
|---|---|
| 我负责 new/delete | 所有权系统（unique_ptr/shared_ptr）负责释放 |
| 类型名必须手写 | auto 推导 + 结构化绑定 |
| 回调 = 写独立函数 + 函数指针 | lambda 就地定义 + std::function 容器 |
| 传大对象 = 深拷贝 | 移动语义 O(1) |
| 单线程顺序思维 | 多线程 + 锁/原子，数据竞争是头号敌人 |

第 18 章是《C++ Primer Plus》的终点，也是你职业生涯里"写现代 C++"的起点。本文件夹四个例程把 auto/初始化、智能指针、lambda、移动语义与并发四条主线全部实测验证——请亲手编译运行一遍，把输出和注释里的解析对上号，现代 C++ 就真正是你的了。
