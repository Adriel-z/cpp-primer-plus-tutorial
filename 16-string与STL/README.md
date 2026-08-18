# 16 string 类与 STL——从字符串到泛型编程

> 对应《C++ Primer Plus（第 6 版）》第 16 章《string类和标准模板库》。
> 环境：g++ 15.2 / Ubuntu 26.04 / x86-64 / C++17。本文件夹内所有运行输出均为本机实测（真实粘贴，未手工编造）。

---

## 一、知识点定位

### 从哪来

走到第 16 章，你已经攒下了两大武器库：

- **类（第 10~14 章）**：封装、运算符重载、拷贝构造/赋值、析构、继承、友元——这些在 `std::string` 身上全部得到了实战应用（它就是"用类把字符缓冲管理好"的教科书级产品）；
- **模板（第 8 章）**：函数模板、类模板——STL 的全部容器与算法都是模板。

第 16 章把这两条线拧成一股：**string 是"类"的集大成，STL 是"模板"的巅峰**。本章也是你第一次见到"泛型编程"这个思想：写一份代码，对任意类型、任意容器都适用。

### 到哪去

- 第 17 章：`stringstream` 把 string 与 IO 缝合（文件/内存流）；
- 第 18 章：lambda 的完整语法家族（`constexpr lambda`、可变参数模板、`if constexpr`）——本章先学 80% 的日常用法；
- 99-常见陷阱：迭代器失效、`remove` 不删除、`map::operator[]` 误插入，都是面试高频坑。

> 书中本章（16.2 节）还讲了智能指针（`unique_ptr` / `shared_ptr`）。智能指针属于"内存所有权"主题，本项目归入内存管理相关章节；**本章主线的四段式是：string → 泛型编程思想 → 容器 → 算法/lambda**。

### 本章主线（与例程对应）

| 叙事顺序 | 内容 | 例程 |
|---|---|---|
| ① string | 构造、操作、npos、C 互转、性能、SSO | `01_string类.cpp` |
| ② 泛型编程思想 | 模板 + 迭代器，为什么容器与算法要解耦 | `02_vector与迭代器.cpp` |
| ③ 容器 | vector / list / map / set，复杂度总表 | `02` / `03_list_map_set.cpp` |
| ④ 算法 + lambda | sort / find / copy / transform / remove-erase / lambda | `04_算法与lambda.cpp` |

---

## 二、核心概念讲解（按书中叙事顺序）

### 2.1 string：C 时代字符串问题的最终解

第 4 章你用 `char` 数组存字符串，痛点有四个，`std::string` 逐一解决：

| 痛点 | char 数组 | std::string |
|---|---|---|
| 长度管理 | 手动维护，`strcpy` 越界是头号 CVE 来源 | 自动管理，`size()` 随时可查 |
| 越界 | 不检查，UB | `at()` 抛异常，`[]` 快速但需自律 |
| 比较 | `==` 比较的是**地址**不是内容 | 重载了 `==`，比较内容 |
| 拼接 | `strcat` O(n²) 且要手算缓冲 | `+=` 摊销 O(n)，`reserve` 可控 |

string 底层就是"堆上的字符数组 + 长度 + 容量"，本质是一个管理字符缓冲的类——这解释了为什么第 10~14 章学的拷贝构造、析构、运算符重载在这里全派上了用场。

**两个必须背下来的细节（01 例程实测）：**

1. **`find` 判空惯例**：`find` 找不到时返回 `npos`（`size_t` 最大值，64 位下 = `18446744073709551615` = 2⁶⁴−1）。所以判空永远写 `if (s.find(x) == std::string::npos)`，不能写 `if (s.find(x) < 0)`（`size_t` 无符号，永不为负）。
2. **SSO（小字符串优化）**：libstdc++ 里 `sizeof(std::string) = 32` 字节 = 8 字节指针 + 8 字节长度 + 16 字节联合体。**长度 ≤ 15 的字符串直接存在对象内部那 16 字节里，零堆分配**；超过 15 才上堆，容量按 15→30→60→120 翻倍。这就是为什么大量短字符串场景（日志、token、键值）用 string 也不心疼。

**拼接性能（01 例程实测，30000 次追加 "abc"）：**

| 写法 | 实测耗时 | 复杂度 |
|---|---|---|
| `s = s + piece` | 98.149 ms | O(n²)：每次建临时串、整体拷贝 |
| `s += piece` | 4.391 ms | 摊销 O(n)：几何扩容 |
| `reserve` + `+=` | 3.388 ms | O(n)：零扩容 |

`+=` 比 `s = s + x` 快 **22 倍**。行业铁律：循环拼接用 `+=`，能预知规模就 `reserve`。

### 2.2 泛型编程思想：为什么 STL 要把容器与算法解耦

书的叙事在这里转向一个更大的问题：**排序、查找这些逻辑，难道要为每种容器重写一遍吗？**

- 传统做法：为数组写 `sort_array`、为链表写 `sort_list`、为树写 `sort_tree`……同一份逻辑 N 份拷贝；
- STL 的做法：**容器只管存数据，算法只管处理数据，两者通过"迭代器"对接**。

三个支柱：

1. **模板**：`std::sort` 是函数模板，比较操作（`operator<`）在**编译期**内联进排序循环——这是它比 C 的 `qsort`（运行期函数指针回调）快的根源（04 例程实测 **2.17 倍**）。
2. **迭代器**：把"指向元素 + 前进 + 解引用"抽象成统一接口。对 `vector` 迭代器就是裸指针，对 `list` 迭代器是封装了节点指针的对象——但 `sort`/`find`/`copy` 的代码**只看迭代器接口，不看容器长相**。
3. **解耦的收益**：新增一个容器只需让它提供迭代器，几百个算法自动全部可用；新增一个算法只需按迭代器类别实现一次，所有容器自动受益。

迭代器按能力分五类（真实行业概念，面试常考）：

| 类别 | 能力 | 典型容器 |
|---|---|---|
| 输入/输出迭代器 | 单向走一遍 | istream / ostream |
| 前向迭代器 | 可重复单向走 | forward_list |
| 双向迭代器 | 可 ++ 可 -- | list / map / set |
| 随机访问迭代器 | 支持 +n、[]、< | vector / deque / string |

`range-based for` 的真相就是编译器把它展开成 `begin()`/`end()` 迭代器循环——所以任何提供 `begin/end` 的类型都能用 `for (auto x : c)`。

### 2.3 容器三大家族与复杂度总表（核心价值表）

STL 容器按"存取方式"分三类，**复杂度表是选型的唯一依据**：

| 容器 | 随机访问 | 按值查找 | 头部插入 | 尾部插入 | 中部插入/删除（有迭代器时） |
|---|---|---|---|---|---|
| `vector` | **O(1)** | O(n) | O(n) | O(1) 均摊 | O(n) |
| `deque` | O(1) | O(n) | O(1) | O(1) | O(n) |
| `list` | O(n) | O(n) | O(1) | O(1) | **O(1)** |
| `map` / `set` | — | **O(log n)** | O(log n) | O(log n) | O(log n) |
| `unordered_map` / `unordered_set` | — | **O(1) 均摊** | O(1) 均摊 | O(1) 均摊 | O(1) 均摊 |

配套的真实行业数据：

- **vector 扩容因子**：GCC libstdc++ 与 libc++ 用 **2 倍**，MSVC 用 **1.5 倍**（实测容量序列 1→2→4→8→16→32）。翻倍让扩容总搬移量 ≈ 2×最终容量，摊到每次 `push_back` 是 O(1)；
- **map/set 底层**：红黑树，自平衡二叉搜索树，所有操作 O(log n)，迭代按 key 升序；
- **unordered_map 底层**：哈希表，均摊 O(1)，但无序、有哈希与冲突开销——元素少（几十个）时反而可能比 map 慢。

**选型口诀**：要下标访问 → vector；要频繁中间插入/删除 → list；要按键查找且有序 → map/set；只求最快查找不管顺序 → unordered_*；永远默认 vector（缓存友好，80% 场景最优）。

### 2.4 算法：只对迭代器说话

`<algorithm>` 的算法按"是否修改元素"分两类：

- **非修改**：`find`、`count`、`count_if`、`for_each`、`equal`、`search`……（只读遍历）
- **修改**：`copy`、`copy_if`、`transform`、`replace`、`remove`、`sort`、`reverse`……（写元素/重排）

两个必会惯用法：

1. **remove-erase**：`std::remove` 是算法，只靠迭代器赋值把"幸存者"挪到前面，**不改变 size**、不知道容器结构；真正的删除必须由容器成员 `erase` 完成。两步缺一不可（04 例程实测：remove 后 size 仍是 7，尾部残留脏数据）。
2. **back_inserter**：`copy_if` 目标容器用 `std::back_inserter(v)` 包一层，边拷边自动 `push_back`，不用预先知道结果大小。

### 2.5 lambda：就地书写的行为

第 8 章的函数指针和第 16 章前文的"函数对象"（仿函数）都能当回调，但都有毛病：函数指针要另写一个具名函数、仿函数要定义一个类。**lambda 是二者的现代替代**——在调用处就地写匿名函数体：

```cpp
auto f = [捕获列表](参数列表) -> 返回类型 { 函数体 };
```

捕获语义是重点（04 例程实测验证）：

| 捕获 | 语义 | 实测 |
|---|---|---|
| `[=]` / `[x]` | 按值拷贝快照 | `base` 改后 `byVal(1)` 仍是 11 |
| `[&]` / `[&x]` | 按引用，看到最新值 | `base` 改后 `byRef(1)` = 101 |
| `[this]` | 捕获 this 指针，可读写成员 | `inc()` 三次后 `count` = 3 |

`std::function` 是"可调用对象的类型擦除容器"：lambda、函数指针、仿函数都能装进去统一调用（04 例程同一个 `op` 先装加法再装乘法）。代价是每次调用有一次间接跳转，**热循环里用 auto/裸 lambda，别用 std::function**。

---

## 三、例程总览表

| 文件 | 演示角度 | 编译运行命令 |
|---|---|---|
| `01_string类.cpp` | 构造 / 操作 / npos / C 互转 / 比较陷阱 / 拼接性能实测 / SSO | `g++ -std=c++17 -Wall -Wextra -pedantic 01_string类.cpp -o /tmp/01_string类.bin && /tmp/01_string类.bin` |
| `02_vector与迭代器.cpp` | 基本用法 / 扩容实测 / reserve 收益 / 迭代器基础 / 迭代器失效 / C 数组互操作 | `g++ -std=c++17 -Wall -Wextra -pedantic 02_vector与迭代器.cpp -o /tmp/02_vector与迭代器.bin && /tmp/02_vector与迭代器.bin` |
| `03_list_map_set.cpp` | list 专属操作 / map 的 operator[] 陷阱 / set 去重 / 复杂度总表 / range-based for | `g++ -std=c++17 -Wall -Wextra -pedantic 03_list_map_set.cpp -o /tmp/03_list_map_set.bin && /tmp/03_list_map_set.bin` |
| `04_算法与lambda.cpp` | sort vs qsort 实测 / find/count/accumulate/copy/transform / remove-erase / lambda 捕获 / std::function | 零警告检查用上面同样命令；**性能实测需 -O2**：`g++ -std=c++17 -O2 04_算法与lambda.cpp -o /tmp/04_算法与lambda_O2.bin && /tmp/04_算法与lambda_O2.bin` |

四个例程全部零警告通过（`-Wall -Wextra -pedantic`），无交互输入，运行完毕自动退出。

---

## 四、例程详解

### 4.1 `01_string类.cpp` —— string 的完整画像

**程序逻辑**：六个小节依次验证六件事——① 六种构造；② append/insert/erase/replace/find/substr 操作链；③ npos 判空惯例；④ c_str()/data() 互转与 char* 比较陷阱；⑤ 三种拼接方式的计时对比；⑥ SSO 与容量增长。

**关键行**：

- `std::string s4(s1, 1, 3)`：子串构造，`[1,4)` 区间取出 "ell"——所有 string 区间都是**左闭右开**；
- `if (miss == std::string::npos)`：判空惯例，永远和 npos 比；
- `char* q = s.data(); q[0] = 'A';`：C++17 起 data() 返回可写指针，直接改内容；
- `s.reserve(N * 3)`：预分配精确容量，三次拼接方案里最快。

**运行结果逐行解析**（关键数字）：

- `s3=[xxxxx] s4=[ell]`：填充构造 5 个 'x'、子串构造取 [1,4) 均正确；
- 操作链：`I like C++` → append → `I like C++ and STL` → insert(7) → `I like really C++ and STL` → erase(0,2) → `like really C++ and STL` → replace(0,4,"You") → `You really C++ and STL`。每一步的字符串都精确印证"下标区间 [pos, pos+n)"语义；
- `npos = 18446744073709551615`：2⁶⁴−1，size_t 最大值，"找不到"与"位置 0"天然区分；
- `rfind('.') = 13` 且 `substr(14) = "com"`：从右往左找 + 取子串 = 提取域名后缀的惯用法；
- `&ca[0] == &cb[0]: false` vs `sa == sb: true`：C 字符串比地址、string 比内容——C 时代最经典的 bug，换成 string 直接消失；
- **计时**：`s = s + piece` 98.149 ms vs `+=` 4.391 ms vs `reserve+ +=` 3.388 ms。`+=` 快 22 倍，因为 `s = s + x` 每次迭代整体拷贝当前内容（总拷贝量 ≈ 3×30000²/2 = 13.5 亿字节），O(n²)；
- `sizeof(std::string) = 32`：8 指针 + 8 长度 + 16 SSO 联合体；
- 长度 0 和 15 时 `data()` 偏移都是 16 字节（数据在对象内部 → 零堆分配）；长度 16 时容量 15→30、偏移变成 −31835394772704（跳到堆，堆地址 0x55.. 比栈 0x7f.. 低约 46 TB 虚拟地址）；之后 30→60→120 严格 2 倍扩容。

### 4.2 `02_vector与迭代器.cpp` —— 动态数组的里里外外

**程序逻辑**：六个小节——① 基本用法（at 越界抛异常）；② 17 次 push_back 打印 size/capacity 观察扩容；③ 1000 万次 push_back 有无 reserve 计时；④ 迭代器五类操作；⑤ 迭代器失效演示 + erase 正确用法；⑥ data() 与 C 数组互操作。

**关键行**：

- `v.at(5)`：越界抛 `std::out_of_range`（`[]` 不检查，是 UB）；
- `it = ev.erase(it)`：erase 返回被删元素的下一个迭代器——删除循环的正确写法；
- `cv.insert(cv.begin(), arr, arr + 5)`：C 数组名就是指针，天然是迭代器。

**运行结果逐行解析**：

- `size=3 capacity=4`：vector 总是"多备一点"，避免每次追加都扩容；
- 扩容序列 `1→2→4→8→16→32`：**2 倍翻倍实测确认**（GCC libstdc++）。第 3 个元素 push 时 capacity 从 2 跳 4 = 一次"申请新内存 + 搬移 2 个旧元素 + 释放旧内存"；
- **reserve 实测**：无 reserve 170.656 ms vs 有 reserve 120.393 ms（约慢 1.4 倍）；内存差距更扎眼：无 reserve 最终 capacity = 16777216 = 2²⁴（10M 向上取整到 2 的幂），有 reserve 正好 10000000——按 int 4 字节算，**64 MiB vs 38 MiB，白白多占约 68% 内存**。教训：能预知规模就 reserve，省时间更省内存；
- 迭代器失效：扩容前 `data()=0x..94a0`、扩容后 `data()=0x..9fd0`，而旧迭代器 `&*it` 仍 = 0x..94a0——指向已 free 的旧缓冲。此时 `*it` 是 UB（脏数据或段错误）。**任何可能扩容/删除的操作后，旧迭代器一律作废**；
- erase 循环删掉全部偶数，剩 `1 3 5 7 9`；
- `v.data() == &v[0]: 1`、`memcpy` 后 `buf[2] = 300`：vector 与 C 接口（qsort/send/glBufferData）无缝衔接。

### 4.3 `03_list_map_set.cpp` —— 链表、映射、集合

**程序逻辑**：① list 的 splice/merge/unique/remove；② map 的 operator[] 陷阱与 find/count 判存在；③ set 去重；④ 打印复杂度总表。

**关键行**：

- `l1.splice(l1.begin(), l2)`：把 l2 全部节点"搬"进 l1，O(1)，只改指针不拷贝；
- `int v = score["David"]`：**陷阱行**——David 不存在，operator[] 自动插入 (David, 0)，读变写；
- `if (score.find("Eve") == score.end())`：判存在的正确姿势，find/count 都不插入。

**运行结果逐行解析**：

- `splice 后 l1: 100 200 0 1 2 3 4，l2 变空: size=0`：节点被"搬"走不是"拷"走，O(1) 的代价是源容器被掏空；
- `merge 后 a: 1 2 3 4 5 6`：两个已排序链表归并，仍有序；
- `sort+unique+remove 后: 1 3`：先排序让相同值相邻，unique 删相邻重复，remove 按值删——三步缺一不可；
- **map 陷阱**：`score["David"] 读到了 0，但 map 大小变成 4`——一次只读操作悄悄变成写操作。在配置读取、词频统计里这会造成"凭空多出键"的诡异 bug；
- map 迭代 `Alice=90 Bob=85 Carol=88 David=0`：红黑树中序遍历，按键升序；
- set：8 个输入去重后剩 5 个 `1 3 5 7 8`，自动升序；
- 复杂度总表（见 2.3 节表）：**这张表就是选型答案**——要下标访问选 vector，频繁中间插入选 list，按键查找有序选 map/set，只求快选 unordered_*。

### 4.4 `04_算法与lambda.cpp` —— 算法与 lambda 全家桶

**程序逻辑**：① sort 实测（std::sort vs qsort）；② find/count/count_if；③ accumulate；④ copy/copy_if/transform；⑤ remove-erase 惯用法；⑥ lambda 捕获语义 + 泛型 lambda + for_each；⑦ std::function。

**关键行**：

- `std::sort(v1.begin(), v1.end())` vs `qsort(v2.data(), v2.size(), sizeof(int), cmpInt)`：同一份 500 万随机数据，两种排序；
- `auto newEnd = std::remove(...)` + `rv.erase(newEnd, rv.end())`：两步删除；
- `auto byVal = [base](int x) {...}` / `auto byRef = [&base](int x) {...}`：值捕获 vs 引用捕获；
- `return [this]() { ++count; };`：捕获 this 的 lambda 修改成员。

**运行结果逐行解析**：

- **sort 实测（-O2）**：std::sort **473.843 ms** vs qsort **1026.076 ms**，**快 2.17 倍**，结果完全一致。根源：std::sort 的比较操作符在编译期内联（模板），qsort 每次比较都走函数指针回调 + void* 解引用，500 万 × log₂500 万 ≈ 1.1 亿次比较把间接调用开销放大了 1.1 亿倍。**行业结论：C++ 里排序用 std::sort，qsort 只留给必须兼容 C 的场合**（这也是为什么 04 例程的实测必须在 -O2 下做——不开优化时函数调用开销会掩盖内联优势）；
- `count_if(奇数) = 8`：{3,1,4,1,5,9,2,6,5,3,5} 里奇数恰好 8 个；
- `购物车合计 = 152.39 元`：accumulate 初值 0.0（double）保住精度——初值写 0 会截断成 152；
- **remove-erase**：remove 后 `size = 7`（没删！），内容 `1 3 4 5 4 2 5`——前 4 个是幸存者，尾部 `4 2 5` 是"有效但未指定"的脏数据；erase 后 `size = 4`，内容 `1 3 4 5`。remove 不直接删，因为它只靠迭代器赋值工作、不知道容器结构；
- lambda 捕获：`byVal(1) = 11`（快照 base=10）vs `byRef(1) = 101`（当前 base=100）——**按值捕快照、按引用看最新**；
- `[this]`：`inc()` 三次后 `c.count = 3`，lambda 直接改了对象的成员；
- 泛型 lambda：`add(1,2)=3`、`add(1.5,2.5)=4`，同一份代码按实参类型实例化两次；
- std::function：同一个 `op` 先装加法（`op(3,4)=7`）再装乘法（`op(3,4)=12`），类型擦除让可调用对象能像值一样存换。

---

## 五、用法与注意事项（工程实践）

1. **循环拼接字符串**：用 `+=` 或先 `reserve`，绝不用 `s = s + x`（O(n²)，实测慢 22 倍）。
2. **find 判空**：永远 `== std::string::npos`；`size_t` 无符号，`>= 0` 是恒真式。
3. **迭代器失效黑名单**：`vector`/`string` 的任何扩容操作（push_back 超容量、insert、reserve 加大）、`erase` 之后，旧迭代器/引用/指针全部作废；`list`/`map`/`set` 的迭代器只在 erase 该元素时失效（节点式容器的优势）。
4. **map 判存在**：用 `find`/`count`，不要用 `operator[]` 试探（会自动插入默认值）；要"取或给默认"才用 `operator[]`。
5. **remove 之后必须 erase**：`std::remove` 不改 size，`v.erase(std::remove(...), v.end())` 是标准两步。
6. **at() vs []**：性能敏感用 `[]`（不检查），安全敏感用 `at()`（抛异常）；调试期可先全用 `at()`。
7. **accumulate 初值类型**：决定结果类型，double 数据用 `0.0`。
8. **lambda 捕获生命周期**：按引用捕获的变量在 lambda 存进 `std::function` 并逃逸出作用域后会悬垂——逃逸的 lambda 尽量按值捕获。
9. **默认 vector**：除非有明确理由（频繁中间插入、需要有序按键查找），一律 vector。

---

## 六、面试与工程实战要点

1. **vector 扩容机制**：2 倍（GCC/libc++）/1.5 倍（MSVC）翻倍，均摊 O(1)；`reserve` 只开容量不动 size，`resize` 改 size 并可能构造元素。
2. **为什么 std::sort 比 qsort 快**：模板编译期内联比较 vs 函数指针运行期回调（实测 2.17 倍）。
3. **迭代器失效**：能说出"vector 扩容后所有迭代器失效，list/map 只有被删元素失效"= 过关。
4. **remove-erase 原理**：remove 是算法、只挪不移除、不改 size；erase 是容器成员、真删除。一句话讲清两者分工。
5. **map::operator[] 陷阱**：读不存在的键会插入默认值——查配置时键凭空出现。
6. **SSO**：libstdc++ 15 字符内零堆分配；`sizeof(std::string)` 在 64 位 GCC 上是 32 字节。
7. **lambda 捕获**：`[=]` 快照、`[&]` 引用、`[this]` 改成员、泛型 lambda 按实参实例化。
8. **选容器**：能背出复杂度表并给出"为什么默认 vector"（缓存友好、连续内存）。
9. **npos**：`size_t` 最大值 2⁶⁴−1，判空惯例 `== npos`。
10. **std::function 开销**：类型擦除有间接调用，热路径用 auto/模板。

---

## 七、本章实测数据汇总（本机 g++ 15.2 / Ubuntu 26.04 / x86-64）

| 实测项 | 数据 | 印证知识点 |
|---|---|---|
| `std::string::npos` | 18446744073709551615（2⁶⁴−1） | find 判空惯例 |
| `sizeof(std::string)` | 32 字节 | libstdc++ 布局：8 指针+8 长度+16 SSO |
| SSO 阈值 / 扩容 | ≤15 字符无堆分配；15→30→60→120 | 小字符串优化 + 2 倍扩容 |
| 拼接 `s=s+x` vs `+=` vs `reserve+` | 98.149 / 4.391 / 3.388 ms | O(n²) vs 摊销 O(n) vs O(n) |
| vector 容量序列 | 1→2→4→8→16→32 | GCC 2 倍扩容因子 |
| push_back 1000 万：无/有 reserve | 170.656 / 120.393 ms；capacity 16777216 / 10000000（64 vs 38 MiB） | reserve 省时省内存 |
| std::sort vs qsort（500 万 int，-O2） | 473.843 / 1026.076 ms，快 2.17 倍 | 模板内联 vs 函数指针回调 |
| 复杂度总表 | vector 随机 O(1)；list 插入 O(1) 访问 O(n)；map/set 全 O(log n)；unordered O(1) 均摊 | 选容器依据（行业公认） |
