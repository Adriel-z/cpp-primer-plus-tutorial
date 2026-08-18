# 03-字符串

> 对应《C++ Primer Plus(第 6 版)》**第 4 章"复合类型"之字符串部分(4.1~4.3)**。
> 本章叙事顺序:为什么需要字符串 → 字符数组与 `'\0'` 终止符 → 字符串字面量与指针 → 输入与安全 → 迈向 `std::string`。
> 核心主题一句话:**C 风格字符串的安全问题**(缓冲区溢出是 C/C++ 世界最臭名昭著的漏洞来源)。

---

## 一、知识点定位:从哪来、到哪去

| 方向 | 内容 |
|---|---|
| 前驱(01-指针 / 02-数组) | 指针即地址、数组与下标、栈/堆/静态区——字符串就是"字符的数组 + 指针",前两章的模型这里全部用上 |
| 本文件夹(03-字符串) | C 风格字符串(`char[]` + `'\0'`)的存储、遍历、函数与安全;输入;引出 `std::string` |
| 后继(16-string与STL) | `std::string` 的完整类接口、容量管理、迭代器、`string_view` 与 STL 的关系 |
| 书中位置 | 第 4 章先讲数组,再讲字符串(4.1 字符串简介)、结构体(4.2)、`string` 类(4.3)——字符串夹在"数组"与"类"之间,是承上启下的枢纽 |

书中在第 4 章先花大篇幅讲 C 风格字符串(`char` 数组 + 空字符结尾),再引出 `std::string` 类,叙事逻辑正是:先让你被 C 风格字符串的脆弱彻底说服,才会珍惜 `std::string` 的安全。本文件夹完全复刻这条叙事线。

---

## 二、为什么需要字符串

程序处理的数据不只有数字,还有文本:用户名、路径、日志、报文、命令行参数……文本在内存里就是**一串字节**。问题在于:一串字节,长度怎么知道?

- 方案 A:**另存一个长度变量**。可行,但每个字符串都要多带一个数字,传递时要成对传递,极易出错。
- 方案 B(历史选择):**用特殊字节标记结尾**。约定:字符 `'\0'`(ASCII 码 0,叫**空字符 / null character / NUL**)表示"字符串到此为止"。这就是 **C 风格字符串(C-style string)**。

方案 B 诞生于 1970 年代的 C 语言,优点是实现极简(一段连续字节 + 一个 0),缺点是**没有任何地方记录"容量"**——所有函数只知道"从哪开始",不知道"到哪为止是安全的"。这一缺点的后果,就是本文件夹的主角:缓冲区溢出。

ASCII 码速查(字符串常用):`'\0'`=0,`'0'`=48,`'A'`=65,`'a'`=97,`' '`(空格)=32,`'\n'`=10。

---

## 三、字符数组与 `'\0'` 终止符

### 3.1 存 "hello" 需要 char[6],不是 char[5]

`"hello"` 有 5 个字符,但作为 C 风格字符串存放时,必须**多留 1 个字节放 `'\0'`**:

```cpp
char word[6] = "hello";   // 6 = 5 个字符 + 1 个 '\0',刚刚好
```

为什么 `char[5]` 不行?`g++ 15.2` 实测直接编译错误:

```
error: initializer-string for 'char [5]' is too long [-fpermissive]
```

这是编译器提供的少数"免费安全带"之一:字符串字面量初始化数组时,编译器会检查数组容量够不够放下**含终止符**的全部字节。注意用**字符列表**初始化就能绕过去:`char a[5] = {'h','e','l','l','o'}` 没有 `'\0'`,能编译,但 `a` 从此不是合法 C 字符串——`strlen(a)` 会越界扫描(实测见 01 例程,读到 13 才停,正确值 5)。

### 3.2 sizeof 与 strlen:一个含终止符,一个不含

| 表达式 | 结果 | 何时求值 | 含义 |
|---|---|---|---|
| `sizeof("hello")` | 6 | 编译期 | 数组总字节数,**含** `'\0'` |
| `strlen("hello")` | 5 | 运行期 | 从首地址数到 `'\0'`,**不含**终止符 |
| `sizeof("")` | 1 | 编译期 | 空串也占 1 字节(那 1 字节就是 `'\0'`) |
| `strlen("")` | 0 | 运行期 | 空串长度 0 |

逐字节打印 `"hello"` 的内存,能看到 `104 101 108 108 111 0`——前 5 个是 `h e l l o` 的 ASCII 码,最后那个 0 就是终止符(实测见 01 例程第 1 部分)。

### 3.3 strlen 的原理与复杂度

`strlen` 的实现就是"从首地址逐字节数到 `'\0'` 为止",复杂度 **O(n)**(01 例程用手写 `myStrlen` 复现了它)。由此推出两个重要推论:

1. **缺 `'\0'` 就出大事**:`strlen` 会一直扫下去,直到在内存里撞见一个 0 字节——读到的是别人的数据。这是"缓冲区过读(over-read)",2014 年震惊世界的 **Heartbleed(CVE-2014-0160)** 就是 OpenSSL 中因长度未校验导致的过读。
2. **循环条件里写 `strlen` 是 O(n²) 陷阱**:
   ```cpp
   for (size_t i = 0; i < std::strlen(s); ++i) ...   // 每轮都重扫一遍,O(n²)
   ```
   100 万字符的字符串 = 10¹² 次比较。正确做法是先把长度存进变量。

### 3.4 strcpy / strcat:危险函数三件套

- `strcpy(dst, src)`:把 `src` 逐字节拷到 `dst`(含 `'\0'`)。**完全不检查 `dst` 有多大**,契约要求调用者保证 `dst` 容量 ≥ `strlen(src)+1`。
- `strcat(dst, src)`:从 `dst` 的 `'\0'` 处开始追加,同样不检查容量,安全前提是 `dst` 容量 ≥ `strlen(dst)+strlen(src)+1`。
- 违反契约就是**缓冲区溢出(buffer overflow)**:写入越过缓冲区边界,改写相邻内存(01 例程第 4 部分用"哨兵变量"实测:溢出后 guard 从 `0x11223344` 变成 `0x21646c72`,被写入的正是源字符串第 8~11 字节 `'r','l','d','!'`)。

真实后果的行业数据:

- **1988 年 Morris 蠕虫**:利用 `fingerd` 中基于 `gets` 的缓冲区溢出(另有 sendmail 后门、弱口令两个途径)传播,感染约 6000 台机器,约占当时互联网的 **10%**,这是历史上第一次大规模蠕虫事件([Atlas Obscura](https://www.atlasobscura.com/articles/in-1988-one-rogue-worm-shut-down-10-percent-of-the-internet))。
- 微软安全响应中心(MSRC)公开统计:过去十余年中,其漏洞(CVE)里约 **70% 是内存安全问题**;Google Chrome 安全团队报告过同样量级的结论(约 70% 的严重安全缺陷与内存安全相关)。
- MITRE 的 **CWE Top 25(2023)**:越界写 **CWE-787(Out-of-bounds Write)** 连续多年位列第一([The Register](https://www.theregister.com/security/2023/06/29/its-2023-and-out-of-bounds-write-bugs-are-still-number-one/))。`strcpy`/`strcat` 对应 CWE-120(拷贝前不检查大小)、CWE-121(栈缓冲区溢出)。

### 3.5 编译器与 ASan:两道防线

1. **编译期(静态)**:源是字面量/定长数组时,`g++ -Wall` 的 `-Wstringop-overflow` 能直接报越界。但来源是运行时数据(用户输入、网络)时,编译器不知道长度,**抓不住**。
2. **运行期(动态)**:**AddressSanitizer(ASan, `-fsanitize=address`)** 在每次读写时插入检查,越界即报错(01 例程注释里贴了真实报告:`heap-buffer-overflow ... READ of size 6 ... 0 bytes after 5-byte region`)。**工程实践:开发/CI 阶段用 ASan 跑测试,是抓这类问题的标准手段。**

### 3.6 正确做法:strncpy / strncat 及它们的坑

```cpp
void safeCopy(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) return;
    std::strncpy(dst, src, dstSize - 1);   // 最多拷 dstSize-1 个
    dst[dstSize - 1] = '\0';               // 手动补终止符,这行不能省!
}
```

`strncpy` 的坑(与 `strncat` 不同,务必分清):

| 函数 | src 较长时 | src 较短时 | 是否保证 `'\0'` 结尾 |
|---|---|---|---|
| `strncpy` | 拷 n 个,**不补** `'\0'` | 剩余位置**补 `'\0'`**(有清零开销) | 不保证,必须手动补 |
| `strncat` | 追加 n 个 | 追加到 `'\0'` 为止 | **总是**补 `'\0'` |

`strncat` 的参数 n 是"剩余容量 - 1"(不是总容量!),这是最常见的误用点。工业界的其他安全方案:BSD 世界的 `strlcpy`/`strlcat`(OpenBSD 发明,glibc 不提供)、C11 Annex K 的 `strcpy_s`(微软生态常用,有争议)、以及终极答案 `std::string`(见第六节)。

### 3.7 gets:被标准"处决"的函数

`gets(buf)` 连缓冲区大小都传不了,输入多长就写多长——溢出无解。标准委员会的处置是直接移除(实测见 01 例程第 7 部分):

- **C11(2011)**:从 C 标准库移除 `gets`;
- **C++14**:弃用 `std::gets`;**C++17**:彻底移除。
- 本机实测编译错误:严格 C11 下 `error: implicit declaration of function 'gets'`;C++17 下 `error: 'gets' is not a member of 'std'`。

现代替代:`std::cin.getline(buf, n)`、`fgets(buf, n, stdin)`、`std::getline(std::cin, std::string)`。

---

## 四、字符串字面量与指针

### 4.1 字面量的类型与存放位置

- `"hello"` 在 C++ 中的类型是 **`const char[6]`**(数组);在 C 语言中是 `char[6]`(无 const)——但无论哪种语言,修改字面量都是未定义行为,C++ 干脆在类型层面禁止。
- 字面量被编译器放进可执行文件的 **`.rodata`(只读数据)段**。实测证据(`readelf`/`objdump`,见 02 例程):
  - `objdump -s -j .rodata` 能看到 `"hello"`、`"immutable"` 的字节就躺在 `.rodata` 里;
  - `readelf -lW` 显示承载 `.rodata` 的 LOAD 段标志是 **`R`(只读,无 W)**。
- 加载器按段标志把页面映射为"只读",所以**写字面量 = 写只读页 = CPU 触发缺页异常 = SIGSEGV = 段错误**。这不是 C++ 的检查,是硬件兜底。

### 4.2 修改字面量:实测崩溃(未定义行为的现场)

02 例程用 `fork()` 开子进程去"作死",父进程用 `waitpid` 观察——实测输出:

```
子进程被信号 11 (SIGSEGV=11) 杀死
shell 眼中的退出码 = 139 (128 + 11,POSIX 惯例)
父进程安然无恙 —— 崩溃被隔离在子进程里,便于观察
```

要点:

- 退出码 **139 = 128 + 11**(POSIX 惯例:被信号 N 杀死的进程,shell 看到 128+N);
- 直接写 `char* p = "immutable"` 会触发 g++ 的 `-Wwrite-strings` 警告(实测原文:`ISO C++ forbids converting a string constant to 'char*'`);例程用 `const_cast` 强行演示,注释里明确警告真实代码禁止;
- 这也解释了"未定义行为"为什么危险:**编译器不拦、运行时不查,只在某个机器上以某种方式炸掉**,而且炸法不可预测(崩溃/数据损坏/被攻击利用都有可能)。

### 4.3 相同字面量会被编译器合并

内容完全相同的两个字面量,`g++`(默认 `-fmerge-constants`)只存一份,指针相等(实测:`a == b` 为真)。注意:这是实现行为,标准不保证;**不要**用指针比较字符串内容,应该用 `strcmp` 或 `std::string` 的 `==`。

### 4.4 指针遍历 vs 下标遍历

关键等式:**`a[i]` 就是 `*(a + i)` 的语法糖**——数组下标操作本质就是指针算术。因此两种遍历是同一件事:

```cpp
for (size_t i = 0; i < std::strlen(s); ++i) putchar(s[i]);  // 下标:需要长度
const char* p = s;
while (*p != '\0') { putchar(*p); ++p; }                     // 指针:遇 '\0' 停,无需长度
```

`-O2` 下两者生成相同汇编;指针遍历不依赖长度、遇到 `'\0'` 自然停,是 C 风格字符串的经典惯用法。02 例程第 5 节实测:`s[3]` 与 `*(s+3)` 地址完全相同。

### 4.5 char* 与 const char*:四种形态

| 写法 | 指向的字符 | 指针本身 | 说明 |
|---|---|---|---|
| `char*` | 可写 | 可改 | 指向**可变内存**时才能安全写 |
| `const char*` | 只读(通过该指针) | 可改 | 最常用的只读视图 |
| `char* const` | 可写 | 不可改 | 指针锁死 |
| `const char* const` | 只读 | 不可改 | 全锁 |

转换规则:**`char*` → `const char*` 隐式转换,安全**(加一层只读承诺);**`const char*` → `char*` 必须 `const_cast`,危险**(撕掉承诺,若真指向只读区,写即崩溃)。工程惯例:只读参数一律 `const char*`,既表达意图,又能同时接收 `char*`/`const char*` 实参。

### 4.6 生命周期:字面量可安全返回,局部数组不行

```cpp
const char* good() { return "static literal"; }  // 安全:字面量是静态存储期,活到程序结束
const char* bad()  { char a[8] = "tmp"; return a; }  // 悬垂:栈上数组在函数返回后作废
```

判断依据:返回的指针指向的**对象**的生命周期。字面量活到程序结束;局部数组只活到函数返回(详见 01-指针 文件夹)。

---

## 五、输入与安全

(03 例程完整演示,这里讲原理与结论)

### 5.1 cin >> 遇空白停止

`operator>>` 读字符串的规则:**跳过前导空白 → 读到下一个空白为止 → 空白留在流里**。所以输入 `"Zhang San 25"`,三次 `>>` 依次得到 `Zhang` / `San` / `25`——想读"全名"却只拿到第一个词的坑由此而来,残留内容还会污染后续读取。

### 5.2 cin.getline 与 cin.get 的区别

| 函数 | 读什么 | `'\n'` 去哪了 |
|---|---|---|
| `cin.getline(buf, n)` | 一整行(最多 n-1 字符) | **消费掉**,下次直接读下一行 |
| `cin.get(buf, n)` | 一整行(最多 n-1 字符) | **留在流里**,紧接着再 get 会读到空串 |
| `cin.get()`(无参) | 一个字符 | —— |

实测:get 之后 `peek()` 看到流里第一个字符是 ASCII 10(`'\n'`),第二次 `get` 读到空串;修复方法是 `get(buf, n)` 后再调一次无参 `get()` 把 `'\n'` 吃掉。

### 5.3 >> 与 getline 混用:换行残留

先 `>>` 读数字 25,`'\n'` 残留;紧接着 `getline` 读到空串。修复:`std::cin.ignore(1024, '\n')` 丢弃残留。"数字后跟一行文本"的输入格式极常见(配置文件、命令行应答),这个坑几乎必踩。

### 5.4 istringstream:把文本变成数据流

`std::istringstream` 把字符串当输入流用,是"文本 → 结构化数据"的标准工具:

- **CSV 风格**:`std::getline(iss, field, ',')` 按分隔符拆字段,`std::stoi`/`std::stod` 转数值;
- **空白分隔数值**:`iss >> n >> d`,并检查流状态——解析失败时流进入 **fail 状态**,`if (iss >> n >> d)` 为假。**解析外部数据(配置文件、网络报文)必须检查失败**,这是"输入不可信"安全意识的起点。

---

## 六、迈向 std::string(承上启下)

同一个任务"读一整行任意长度的文本",两种写法(03 例程第 5 节实测):

| 任务 | C 风格(`char[]`) | `std::string` |
|---|---|---|
| 读一行任意长 | `getline(buf, n)` 截断(实测 46 字符只留 15) | `getline(cin, s)` 自动扩容,全装下 |
| 拼接 | `strcat` 要手动算剩余容量 | `s + t` 直接写,内部管理 |
| 求长度 | `strlen` O(n) 扫描 | `s.size()` O(1) 直接读成员 |
| 比较 | `strcmp` 逐字符 | `s == t` 重载运算符 |
| 越界风险 | 高(本文件夹全部内容的来源) | 自动管理,不越界 |

数量级实测:`std::string(10000000, 'a')` 装 1000 万个字符(约 9.5 MiB)毫无压力(数据在堆上);而栈上数组受默认栈上限约束(本机实测 `ulimit -s` = 8192 KB,8 MiB),`char[10000000]` 直接栈溢出。

`std::string` 是 `<string>` 中的类,自动管理内存、可拼接、可比较、永不越界。它与 C 风格字符串不是对立关系——内部通常仍是字符数组,`c_str()` 可以把内容交给 C 风格 API。完整讲解(构造/容量管理/迭代器/`string_view`/与 STL 的关系)在第 **16 文件夹 "16-string与STL"**。书中第 4 章 4.3 节也正是这样过渡的。

---

## 七、例程总览表

| 文件 | 演示角度 | 编译运行命令 |
|---|---|---|
| `01_C风格字符串.cpp` | 字符数组与 `'\0'`、`sizeof` vs `strlen`、缺终止符越界、`strcpy` 溢出改写相邻变量、`strncpy`/`strncat` 正确用法、`gets` 被 C11/C++17 移除 | `g++ -std=c++17 -Wall -Wextra -pedantic 01_C风格字符串.cpp -o /tmp/01_C风格字符串.bin && /tmp/01_C风格字符串.bin` |
| `02_字符串字面量与指针.cpp` | 字面量的类型与 `.rodata` 存储(readelf/objdump 证据)、修改字面量实测段错误(退出码 139)、相同字面量合并、指针 vs 下标遍历、`char*`/`const char*` | `g++ -std=c++17 -Wall -Wextra -pedantic 02_字符串字面量与指针.cpp -o /tmp/02_字符串字面量与指针.bin && /tmp/02_字符串字面量与指针.bin` |
| `03_字符串输入与安全.cpp` | `cin >>` 遇空白停止、`getline`/`get` 区别与换行残留、`istringstream` CSV/数值解析与 fail 检查、`std::string` 安全对比(承上启下) | `g++ -std=c++17 -Wall -Wextra -pedantic 03_字符串输入与安全.cpp -o /tmp/03_字符串输入与安全.bin && /tmp/03_字符串输入与安全.bin` |

> 三个例程均无交互输入(键盘输入用 `istringstream` 注入模拟),直接运行到退出。
> 额外工具命令(检测越界,真实行业实践):
> `g++ -std=c++17 -fsanitize=address -g 01_C风格字符串.cpp -o /tmp/01_asan.bin && /tmp/01_asan.bin`

---

## 八、例程详细解读

### 8.1 01_C风格字符串.cpp —— 把"字符串安全"讲透

**程序逻辑**(8 个部分):逐字节观察 `"hello"` → 预留终止符空间 → strlen 的 O(n) 与性能陷阱 → strcpy 溢出实测 → 编译器与 ASan 两道防线 → strcat 与 strncat → gets 的移除 → 小结。

**关键行**:

- `const char hello[] = "hello";` 后逐字节打印 ASCII,看到 `104 101 108 108 111 0`——终止符"看得见";
- `struct Target { char buf[6]; int guard; char rest[64]; };` —— 用结构体布局固定"哨兵"位置,让溢出可复现。最初的版本没有 `rest`,溢出直接把相邻 `std::string` 对象踩坏、程序段错误退出码 139——这本身就是"溢出改写相邻内存"的真实证据;加 `rest` 后越界数据被限制在结构体内,guard 被改写的现象稳定复现;
- `unsafeCopy(t.buf, payload.c_str())` 用运行时来源(52 字符)绕过编译期静态检查,复现真实场景;
- 手写 `myStrlen`/`myStrlenPtr` 复现 strlen 原理;指针版本用 `p - s` 求长度,呼应 01-指针。

**运行结果逐行解析**(真实输出全文见文件末尾注释块):

- `sizeof(hello) = 6`、`strlen(hello) = 5`:类型视角(数组,含终止符)与函数视角(数到 `'\0'`,不含)差 1 是常态;
- `strlen(缺终止符数组) = 13`:没有 `'\0'`,越界扫进相邻数组 8 个字节才停——过读的实锤;
- `payload 长度 52,其中空格 9 个`:strlen 只扫一次;循环条件里写 strlen 则 O(n²);
- **核心证据**:`溢出前 guard = 0x11223344` → `溢出后 guard = 0x21646c72`,小端拆字节 `72 6c 64 21` = `'r','l','d','!'`,正是 `"hello world!"` 的第 8~11 字节——越界数据原样写进了相邻变量;`buf[6]` 只装下 `"hello "`(连终止符都没有);越界数据继续落进 `rest`(`" this payload is"`);
- `safeCopy 结果 [hello world! th] 长度 15`:strncpy + 手动补 `'\0'`,截断但安全——工程原则:安全 > 完整;
- `strcat`/`strncat` 正确用法分别得到 `"Hello, C string!"`(16)与 `"Hello world!"`(12)——前提是调用者算对剩余容量;
- 第 7 部分无输出:gets 在 C++17 下编译不过(实测错误已贴注释),标准库用"移除 API"强制淘汰危险函数。

### 8.2 02_字符串字面量与指针.cpp —— 字面量的"家"与 UB 的现场

**程序逻辑**(7 节):字面量类型 → 三种内存区域地址对比 → fork 隔离演示修改字面量崩溃 → 相同字面量合并 → 指针 vs 下标遍历 → `char*`/`const char*` → 生命周期(注释)。

**关键行**:

- `const char* lit = "hello";` + `sizeof("hello")` 证明类型是 `const char[6]`;
- `fork()` + `waitpid` + `WIFSIGNALED`/`WTERMSIG`:让子进程"作死",父进程观察死法——隔离危险代码的真实手法;
- `char* p = const_cast<char*>(s); *p = 'I';` 演示写只读页(注释里贴了不做强转时 `-Wwrite-strings` 的真实警告原文);
- `readelf`/`objdump` 证据(注释块):`.rodata` 段十六进制里躺着 `"hello"`、`"immutable"`;LOAD 段标志 `R` 无 `W`——写它必段错误的机制。

**运行结果逐行解析**:

- `sizeof("hello") = 6, strlen = 5`:类型与函数视角差异;
- 三个地址:字面量 `0x6095...`(二进制映射内)、栈 `0x7ffe...`(高地址区)、堆 `0x6095...`(另一匿名映射);地址数值每次运行都变——本机实测 `randomize_va_space = 2`(全量 ASLR),这正是"网上教程的地址和你机器不一样"的原因;
- `子进程被信号 11 (SIGSEGV=11) 杀死`、`退出码 = 139`(128+11):修改字面量的典型下场,机制是硬件 MMU 拒绝写只读页;
- `两个相同字面量地址相同? 是`:g++ 合并只读数据(实现行为,非标准保证);
- `s[3] == *(s+3) == 'n'`,两个表达式地址完全相同:下标即指针算术的语法糖;
- `Mutable` → `Cutable`:`char*` 改栈上数组合法;`const char*` 只读;`char* const` 锁指针不锁内容。

### 8.3 03_字符串输入与安全.cpp —— 输入的坑与 std::string 登场

**程序逻辑**(5 个场景):`>>` 空白停止 → `getline`/`get` 区别与修复 → `>>`+`getline` 混用换行残留 → `istringstream` CSV/数值解析 → `std::string` 安全对比(承上启下)。

**关键行**:

- `std::cin.rdbuf(current.rdbuf())`:把 cin 的输入源重定向到 `istringstream`,无交互精确演示——测试领域真实手法;
- `std::cin.getline(buf, 32)` vs `std::cin.get(buf, 32)` + `std::cin.peek()`(偷看换行残留)+ 无参 `get()` 修复;
- `std::cin.ignore(1024, '\n')` 清残留;
- `std::getline(line, field, ',')` + `std::stoi` 解析 CSV;`if (bad >> n >> d)` 检查 fail 状态;
- `std::getline(in, s)`(自由函数,目标 `std::string`)vs `in2.getline(cb, 16)`(成员函数,目标 `char[]`)。

**运行结果逐行解析**:

- 场景 1:`[Zhang]` `[San]` `age = 25`——`>>` 跳过前导空白、遇空白停、空白留在流里;
- 场景 2:`getline` 两次读到两行;`get` 之后流里第一个字符是 ASCII 10,第二次 `get` 读到 `[]` 空串;无参 `get()` 修复后读到 `[World]`;
- 场景 3:未修复 `getline` 读到 `[]`;`ignore` 后读到 `[Alice]`;
- 场景 4:CSV 解析输出 `姓名=John 年龄=25 成绩=88.5`;`"25 88.5"` 成功、`"abc 88.5"` 进入 fail 状态被捕获;
- 场景 5(承上启下):46 字符的句子 `std::string` 整行装下(长度直接报 46)、拼接后 72;`char[16]` 只截断成 `[C++ Primer Plus]`(15 字符,n-1 规则);`std::string(10000000,'a')` size = 10000000——栈数组 9.5 MiB 会超 8 MiB 上限,`std::string` 在堆上毫无压力。

---

## 九、用法与注意事项(工程实践)

1. **能用 `std::string` 就用 `std::string`**。C 风格字符串只出现在:与 C 库交互(`c_str()`)、嵌入式/极简环境、性能热点的手工管理。写新代码默认 `std::string`。
2. **C 风格字符串的"容量"必须显式传递**。任何拷贝/拼接都带上目标容量,并保证 `'\0'` 结尾(`strncpy` 不保证!)。封装成 `safeCopy(dst, dstSize, src)` 这样的函数,别裸用 `strcpy`/`strcat`。
3. **`strncat` 的参数是"剩余容量 - 1",不是总容量**;`strncpy` 的 n 是"总容量 - 1"再手动补 `'\0'`。两个函数的语义不同,背下来不如查文档。
4. **长度只算一次**:循环条件里别写 `strlen`;`sizeof` 只对数组有效,指针传入函数后就退化成 8 字节(64 位),`sizeof(指针)` 不是数组大小。
5. **字符串字面量永远用 `const char*` 接**;`char* p = "..."` 是坏味道(`-Wwrite-strings` 会警告),修改字面量是 UB。
6. **输入处理按"流"想,别按"行"想**:`>>` 与 `getline` 混用前想清楚 `'\n'` 去哪了;解析外部数据一定检查流状态/异常。
7. **测试与 CI**:开发阶段用 `-fsanitize=address -fsanitize=undefined` 编译测试;这两面镜子能把本文件夹讲的所有 UB 照出来。
8. **用工具确认行为,别背网上的玄学**:地址、段布局、崩溃码都随平台/编译器/ASLR 变化;本文所有数字都是本机(g++ 15.2 / Ubuntu 26.04 / x86-64)实测。

---

## 十、面试与工程实战要点

高频考点(按出现频率):

1. **`strlen` 与 `sizeof` 的区别**:一个是运行期 O(n) 扫描到 `'\0'`(不含),一个是编译期数组总字节数(含);对 `char*` 指针做 `sizeof` 得 8(64 位)。
2. **手写 `strlen`/`strcpy`**:实现并指出 `strcpy` 为什么不安全(不检查目标容量),如何写安全版(限长 + 手动终止)。
3. **`gets` 为什么被移除**:无法限制输入长度 → 无解溢出;C11 移除、C++17 移除 `std::gets`;Morris 蠕虫(1988)是其著名受害者。
4. **`strncpy` 的坑**:不保证 `'\0'` 结尾、补零开销、n 的含义;`strlcpy`(BSD)/`strcpy_s`(Annex K)/`std::string` 各是什么来路。
5. **`const char*` 与 `char*` 转换**:隐式方向(`char*`→`const char*` 安全)、`const_cast` 的危险、`char* const` 与 `const char*` 谁锁什么。
6. **字符串字面量修改**:为什么是 UB、实际表现(段错误 139)、`.rodata` 只读段与 MMU 机制。
7. **`a[i]` 与 `*(a+i)`**:等价关系;数组名衰减为指针;`&a` 与 `a` 的区别(进阶)。
8. **输入残留问题**:`>>` 后接 `getline` 的空行坑、`ignore()`、`get` vs `getline` 谁消费换行。
9. **内存安全大势**:约 70% 的 CVE 与内存安全相关(微软/Chrome 公开数据);CWE-787 越界写常年第一;现代对策 = 内存安全语言(Rust)+ 工具链检测(ASan)+ 安全 API(`std::string`)。

---

## 十一、本文件夹使用的真实数据与出处

**本机实测(g++ 15.2 / Ubuntu 26.04 / x86-64,小端)**:

- `sizeof("hello")=6`、`strlen("hello")=5`、`sizeof("")=1`;缺终止符数组 `strlen=13`(越界);
- `strcpy` 溢出:guard `0x11223344 → 0x21646c72`(写入 `'r','l','d','!'`);
- 修改字面量:信号 11(SIGSEGV),退出码 139;相同字面量指针相等;
- `readelf -lW`:承载 `.rodata` 的 LOAD 段标志为 `R`(只读);
- `/proc/sys/kernel/randomize_va_space = 2`(ASLR 全开);`ulimit -s` = 8192 KB;
- `std::string(10000000,'a')` size = 10000000;46 字符行 `char[16]` 截断为 15 字符;
- ASan 实测报告:`heap-buffer-overflow ... READ of size 6 ... 0 bytes after 5-byte region`;
- `gets` 实测编译错误(C11:`implicit declaration`;C++17:`'gets' is not a member of 'std'`);
- g++ 15 实测警告:`-Wstringop-overflow`(字面量越界)与 `-Wwrite-strings`(字面量转 `char*`)。

**行业公认数据(附出处)**:

- Morris 蠕虫(1988):利用 `fingerd` 的 `gets` 类溢出等途径,感染约 6000 台机器、约占当时互联网 10% —— [Atlas Obscura](https://www.atlasobscura.com/articles/in-1988-one-rogue-worm-shut-down-10-percent-of-the-internet);
- 微软 MSRC / Google Chrome 安全团队:约 70% 的安全漏洞与内存安全问题相关(两家各自公开报告过的量级数字);
- MITRE CWE Top 25(2023):CWE-787(越界写)排名第一 —— [The Register](https://www.theregister.com/security/2023/06/29/its-2023-and-out-of-bounds-write-bugs-are-still-number-one/);
- Heartbleed(CVE-2014-0160,2014):OpenSSL 缓冲区过读;
- `gets`:C11(2011)移除;`std::gets` C++14 弃用、C++17 移除;
- 默认栈上限 8 MiB 为 Linux 发行版常见默认值(本机实测 8192 KB)。

---

*本文件夹所有 `.cpp` 均以 `g++ -std=c++17 -Wall -Wextra -pedantic` 零警告通过,运行输出为真实重定向捕获,见各文件末尾"运行结果与解析"注释块。*
