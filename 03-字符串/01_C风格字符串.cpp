// ============================================================================
// 文件名: 01_C风格字符串.cpp
// 知识点: 《C++ Primer Plus》第 4 章"复合类型"之 C 风格字符串部分
//         —— 字符数组与 '\0' 终止符、strlen/strcpy/strcat 的行为与危险、
//            缓冲区溢出的真实后果、gets 为何被 C11/C++17 移除
// 学习目标:
//   1. 理解 "C 风格字符串 = 字符数组 + '\0' 终止符",并用真实数字看懂
//      为什么存 "hello" 需要 char[6] 而不是 char[5]
//   2. 分清 sizeof(编译期求值、含终止符) 与 strlen(运行期扫描、不含终止符)
//   3. 亲眼看到 strcpy 缓冲区溢出把相邻变量的内存改写的真实后果
//   4. 了解 strlen 的 O(n) 本质与"循环条件里写 strlen"的 O(n^2) 性能陷阱
//   5. 理解 gets 被 C11 / C++17 移除的来龙去脉(1988 Morris 蠕虫)
//   6. 掌握 strncpy / strncat 的正确用法,以及它们各自的坑
// 编译运行(必须零警告):
//   g++ -std=c++17 -Wall -Wextra -pedantic 01_C风格字符串.cpp -o /tmp/01_C风格字符串.bin
//   /tmp/01_C风格字符串.bin
// 环境: g++ 15.2 / Ubuntu 26.04 / x86-64 (小端序)
// ============================================================================

#include <cstdio>    // std::printf: 格式化输出,方便逐字节打印 ASCII 值
#include <cstring>   // std::strlen / strcpy / strcat / strncpy / strncat
#include <string>    // std::string: 仅用来构造"运行时才知道长度"的字符串来源
#include <iostream>  // std::cout / std::endl(程序里少量使用)

// ---------------------------------------------------------------------------
// 工具 1: 手写 strlen,理解 strlen 的原理
// ---------------------------------------------------------------------------
// 数组下标版本: 从 s[0] 开始数,遇到 '\0' 停下,复杂度 O(n)(n = 字符串长度)。
// 它不"知道"数组有多大,只能靠 '\0' 判断结束 —— 这就是为什么 '\0' 必须存在。
size_t myStrlen(const char* s) {
    size_t n = 0;               // 计数器从 0 开始
    while (s[n] != '\0') {      // 只要当前字符不是结束符就继续
        ++n;                    // 长度加 1
    }
    return n;                   // 返回不含 '\0' 的字符个数
}

// 指针版本: 让指针 p 从头走到 '\0',最后用"指针相减"得到距离。
// p - s 就是走过多少个字符 —— 这正是"指针就是地址"在字符串上的经典应用。
size_t myStrlenPtr(const char* s) {
    const char* p = s;                       // 拷贝起始地址,不移动 s 本身
    while (*p != '\0') {                     // 解引用看当前字符是否为 '\0'
        ++p;                                 // 指针后移一个 char(1 字节)
    }
    return static_cast<size_t>(p - s);       // 指针相减 = 中间隔了几个元素
}

// ---------------------------------------------------------------------------
// 工具 2: 构造一个"运行时才知道长度"的字符串
// ---------------------------------------------------------------------------
// 真实场景: 文本长度来自用户输入、网络报文、文件内容,编译期根本不知道。
// 这对教学至关重要: 编译器无法静态检查这种 strcpy 是否越界(见第 5 节),
// 这正是 strcpy 危险的根源 —— 检查只能推迟到运行时,甚至没人检查。
static std::string buildRuntimePayload() {
    std::string s = "hello world! ";                         // 先给一部分
    s += "this payload is way longer than 6 bytes";          // 运行时再拼一段
    return s;                                                // 总长 52 字符(不含 '\0')
}

// ---------------------------------------------------------------------------
// 工具 3: 经典的"危险拷贝"—— 用函数边界切断编译器的静态分析
// ---------------------------------------------------------------------------
// strcpy(dst, src): 把 src 逐字节拷到 dst,直到 '\0',包括 '\0' 本身。
// 它完全不检查 dst 有多大 —— 契约要求调用者保证 dst 容量 >= strlen(src) + 1。
void unsafeCopy(char* dst, const char* src) {
    std::strcpy(dst, src);      // 危险写法: 长度全靠调用者自觉
}

// ---------------------------------------------------------------------------
// 工具 4: 工程实践中的"安全拷贝"封装
// ---------------------------------------------------------------------------
// 铁律: 任何 C 风格字符串拷贝,都必须显式告诉目标容量,并保证以 '\0' 结尾。
// strncpy 的坑: 当 src 长度 >= n 时,它不会补 '\0'(所以必须手动补);
// 当 src 较短时,剩余位置全部补 '\0'(有额外清零开销,但结果是安全的)。
void safeCopy(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) {                  // 容量为 0 的缓冲区直接拒绝写入
        return;
    }
    std::strncpy(dst, src, dstSize - 1); // 最多拷 dstSize-1 个字符,留 1 格给 '\0'
    dst[dstSize - 1] = '\0';             // 手动补终止符 —— 这行绝对不能省
}

// ---------------------------------------------------------------------------
// 观察哨: 用来"抓住"越界写入的结构体
// ---------------------------------------------------------------------------
// 内存布局(x86-64 小端): buf 占偏移 0~5;int 需要 4 字节对齐,
// 因此 buf 之后先有 2 字节 padding(偏移 6~7),guard 落在偏移 8~11。
// 若 strcpy 写入超过 6 字节,越界部分会一路踩过 padding 改写 guard。
//
// ⚠️ rest[64] 是"吸收溢出"的缓冲区: 真实程序里越界写会踩到相邻变量(可能是
//    返回地址、指针、金额),演示中我们故意在结构体内留一块缓冲,让 53 字节的
//    越界写入落在结构体内部 —— 这样 guard 被改写的现象可复现,而程序不会因为
//    踩坏 main 的其他栈变量(如 std::string 对象的内部指针)而崩溃。
//    (本文件最初的版本没有 rest,越界写把相邻 std::string 对象踩坏,
//     程序直接段错误退出码 139 —— 这本身就是"溢出改写相邻内存"的真实证据!)
struct Target {
    char buf[6];     // 目标缓冲区: 只有 6 字节,最多放 5 个字符 + 1 个 '\0'
    int  guard;      // "哨兵"变量: 观察越界写入是否波及它
    char rest[64];   // 吸收溢出用的缓冲: 越界数据会继续落在这里
};

// ============================================================================
// 主程序
// ============================================================================
int main() {
    std::cout << "========== 第 1 部分: 逐字节观察 'hello' 与终止符 ==========\n";

    const char hello[] = "hello";        // 编译器自动分配 6 字节: 5 个字符 + 1 个 '\0'
    std::printf("sizeof(hello) = %zu 字节 —— 6 = 5 个字符 + 1 个终止符\n", sizeof(hello));
    std::printf("strlen(hello) = %zu 个字符 —— 不含终止符\n", std::strlen(hello));

    // 把 6 个字节逐个打印成 ASCII 值: 能"看见"数组最后那个值为 0 的字节
    for (size_t i = 0; i < sizeof(hello); ++i) {                  // 遍历全部 6 字节
        std::printf("  hello[%zu] = '%c'  ASCII = %d%s\n",        // %c 打印字符, %d 打印数值
                    i, hello[i], static_cast<unsigned char>(hello[i]),
                    hello[i] == '\0' ? "   <-- 这就是字符串结束符 '\\0',ASCII 码 0" : "");
    }

    // 空字符串: 也有终止符,所以 sizeof 是 1 而不是 0 —— 这是初学者最容易错的地方
    const char empty[] = "";
    std::printf("sizeof(\"\") = %zu,  strlen(\"\") = %zu\n", sizeof(empty), std::strlen(empty));

    // 手写 strlen 与库函数结果一致,证明 strlen 的原理就是"数到 '\0' 为止"
    std::printf("myStrlen(hello) = %zu, myStrlenPtr(hello) = %zu\n",
                myStrlen(hello), myStrlenPtr(hello));

    std::cout << "\n========== 第 2 部分: 必须预留终止符的空间 ==========\n";

    // 编译器帮我们抓错: 数组声明成 char[5] 却想初始化成 "hello"(5 字符 + '\0' = 6 字节)
    // g++ 15.2 实测报错(编译期就拦住,这是 C 风格字符串少数的"免费安全带"):
    //   error: initializer-string for 'char [5]' is too long [-fpermissive]
    // char tooSmall[5] = "hello";    // ← 取消注释即可复现上面的编译错误
    char word[6] = "hello";            // 正确: 6 字节 = 5 字符 + 1 终止符
    std::printf("char word[6] = \"hello\": sizeof=%zu, strlen=%zu —— 刚刚好\n",
                sizeof(word), std::strlen(word));

    // 更隐蔽的坑: 用字符列表初始化,少了 '\0' 也能编译通过!
    // 下面的 a 是 char[5],装着 'h','e','l','l','o',没有终止符 —— 它不是合法 C 字符串。
    // 我们故意在它后面放 b(全是 'X' + 一个 '\0'),让 strlen 的越界"可观察、可复现"。
    // ⚠️ 注意: 对 a 调用 strlen 属于未定义行为(UB),这里只是教学演示;
    //    真实代码绝不允许,可靠检测要靠 AddressSanitizer(见文件末尾实测报告)。
    struct NoNul { char a[5]; char b[9]; };               // 两个数组在内存里紧挨着
    NoNul nn = { {'h','e','l','l','o'},                   // a 没有 '\0'!
                 {'X','X','X','X','X','X','X','X','\0'} }; // b 末尾才有 '\0'
    std::printf("strlen(缺终止符数组) = %zu —— 越界扫进相邻数组才停下,正确值应为 5\n",
                std::strlen(nn.a));

    std::cout << "\n========== 第 3 部分: strlen 的 O(n) 本质与性能陷阱 ==========\n";

    std::string payload = buildRuntimePayload();   // 运行时才知道长度的字符串(52 字符)
    const char* s4 = payload.c_str();              // 取 C 风格视图
    // 性能陷阱(仅注释演示,不执行): 把 strlen 写进循环条件,每轮都从头扫一遍:
    //   for (size_t i = 0; i < std::strlen(s4); ++i) ...   // O(n) 次扫描 × n = O(n^2)
    // 52 字符时是 52 次完整扫描;真实代码里若字符串是 100 万字符,就是 10^12 次比较。
    // 正确做法: 长度只算一次,存进变量。
    const size_t len4 = std::strlen(s4);           // 只扫描一次
    size_t spaces = 0;                             // 统计空格个数(顺便演示下标遍历)
    for (size_t i = 0; i < len4; ++i) {            // 用缓存好的长度作循环边界
        if (s4[i] == ' ') {                        // 下标访问等价于 *(s4 + i)
            ++spaces;
        }
    }
    std::printf("payload 长度 %zu,其中空格 %zu 个\n", len4, spaces);

    std::cout << "\n========== 第 4 部分: strcpy 缓冲区溢出的真实后果 ==========\n";

    // 溢出演示: 52 字符拷进 6 字节缓冲区。来源是运行时字符串,编译器无法静态发现
    // (若来源是字面量,g++ 15 的 -Wstringop-overflow 会在编译期报警,见下方"编译期检测")。
    Target t;                        // buf[6] + padding[2] + guard[4]
    t.guard = 0x11223344;            // 哨兵初值;小端内存里是 44 33 22 11
    std::printf("溢出前: guard = 0x%08x\n", t.guard);
    unsafeCopy(t.buf, payload.c_str());            // ← 溢出发生: 连 '\0' 共 53 字节写进去
    std::printf("溢出后: guard = 0x%08x  <- 相邻变量被越界写入改写了!\n", t.guard);
    std::printf("buf[6] 只装下了: [%.*s] —— 前 6 字节,连终止符都没放下\n", 6, t.buf);
    std::printf("越界数据继续落进 rest 前 16 字节: [%.*s] —— 相邻内存被一路改写\n", 16, t.rest);

    // 解析溢出字节: payload 前 12 个字符是 "hello world!"
    //   buf[0..5]  = 'h','e','l','l','o',' '   (前 6 字节,恰好填满 buf)
    //   padding   = 'w','o'                    (偏移 6~7,结构体内未命名的 2 字节)
    //   guard[0..3]= 'r','l','d','!'           (偏移 8~11,小端读成 0x21646c72)
    std::printf("payload 前 12 字节: ");
    for (size_t i = 0; i < 12; ++i) {            // 打印前 12 个字符
        std::printf("%c", payload[i]);
    }
    std::printf("\n  -> 第 8~11 字节 'r','l','d','!' 恰好写进了 guard 的位置\n");

    // 真实世界的后果: 被改写的相邻变量可能是返回地址、堆指针、金额、权限标志……
    // 攻击者精心构造输入,就能让程序"按他们的数据"继续执行 —— 这就是缓冲区溢出攻击。
    // 行业数据: 微软 MSRC 公开统计,过去十余年其 CVE 中约 70% 与内存安全有关;
    //           MITRE 的 CWE Top 25(2023) 中,越界写 CWE-787 连续多年排第一。

    std::cout << "\n========== 第 5 部分: 编译器与 ASan 如何救你 ==========\n";

    // (a) 编译期静态检测(来源是字面量时): g++ 15 实测警告
    //   warning: 'void* __builtin_memcpy(...)' writing 13 bytes into a region
    //            of size 12 overflows the destination [-Wstringop-overflow=]
    //   结论: -Wall 能抓住"字面量长度已知"的溢出;但来源是运行时数据时抓不住,
    //        因为编译器根本不知道长度 —— 这正是第 4 部分演示的场景。
    //
    // (b) 运行期动态检测: AddressSanitizer(ASan, -fsanitize=address) 实测报告:
    //   ==ERROR: AddressSanitizer: heap-buffer-overflow on address ...
    //   READ of size 6 ... strlen ...
    //   0 bytes after 5-byte region [0x...10,0x...15) allocated by ...
    //   SUMMARY: AddressSanitizer: heap-buffer-overflow (缺 '\0' 的堆数组被 strlen 越界读)
    //   工程实践: 开发/CI 阶段用 ASan 跑测试,是抓这类问题的标准手段。

    // (c) strncpy 是"治标"方案: 它最多拷 n 字节,但必须手动补 '\0'。
    char safe[16];                                   // 16 字节目标
    safeCopy(safe, sizeof(safe), payload.c_str());   // 用安全封装: 最多 15 字符 + '\0'
    std::printf("safeCopy 结果: [%s]  长度 %zu(被截断,但内存安全)\n",
                safe, std::strlen(safe));

    std::cout << "\n========== 第 6 部分: strcat 的危险与 strncat 的正确用法 ==========\n";

    // strcat(dst, src): 从 dst 的 '\0' 处开始追加,同样不检查剩余容量。
    // 安全前提: dst 容量 >= strlen(dst) + strlen(src) + 1,必须调用者自己算。
    // 正确用法示例: 目标容量 64,足够装下全部内容
    char cat[64];
    std::strcpy(cat, "Hello");                        // 先放初值(容量足够)
    std::strcat(cat, ", ");                           // 每次追加都保证容量
    std::strcat(cat, "C string!");
    std::printf("strcat 正确用法: [%s] 长度 %zu\n", cat, std::strlen(cat));

    // strncat 的规则与 strncpy 不同: 它最多追加 n 个字符,并且总是补 '\0'。
    // 需要传给它的 n 是"剩余容量 - 1"(不是总容量!这是最常见的误用)。
    char cat2[32] = "Hello";                          // 总容量 32,已用 5
    size_t remain = sizeof(cat2) - std::strlen(cat2) - 1;   // 剩余 26 个可用位
    std::strncat(cat2, " world!", remain);            // " world!" 8 字节 < 26,安全
    std::printf("strncat 正确用法: [%s] 长度 %zu\n", cat2, std::strlen(cat2));

    std::cout << "\n========== 第 7 部分: gets 为什么被 C11 / C++17 移除 ==========\n";

    // gets 的问题: 它无法指定缓冲区大小,输入多长就写多长,连"剩余空间"的概念都没有。
    // 1988 年 Morris 蠕虫正是利用 fingerd 里的 gets 类溢出传播,感染约 6000 台机器,
    // 约占当时互联网的 10% —— 这是历史上第一次大规模互联网蠕虫事件。
    // 标准委员会的处置(事实):
    //   C11(2011 年): gets 从 C 标准库中移除
    //   C++14: 弃用 std::gets;C++17: 彻底移除
    // 本机实测编译错误(g++ 15.2):
    //   std::gets(buf) 在 -std=c++17 下 -> error: 'gets' is not a member of 'std'
    //   纯 C 的 gets(buf)  在 -std=c11 下 -> error: implicit declaration of function 'gets'
    // 现代替代: std::cin.getline(buf, n) / std::getline(std::cin, std::string) /
    //           fgets(buf, n, stdin)(详见 03_字符串输入与安全.cpp)

    std::cout << "\n========== 第 8 部分: 小结(真实数字) ==========\n";
    std::printf("'hello' 需要 char[6]: 5 个字符 + 1 个 '\\0'(ASCII 0)\n");
    std::printf("strlen 复杂度 O(n);std::string::size() 是 O(1)(见 03 例程)\n");
    std::printf("缓冲区溢出写入的字节会改写相邻内存: 本演示中 guard 从 0x11223344 变成 0x%08x\n",
                t.guard);

    return 0;                                          // 正常退出
}

// ============================================================================
// 运行结果与解析(真实编译运行输出,非手写)
// ============================================================================
// 编译(零警告):
//   g++ -std=c++17 -Wall -Wextra -pedantic 01_C风格字符串.cpp -o /tmp/01_C风格字符串.bin
// 运行:
//   /tmp/01_C风格字符串.bin
//
// [真实输出,原样粘贴自 /tmp/dsh_03_str_01.txt]
//   ========== 第 1 部分: 逐字节观察 'hello' 与终止符 ==========
//   sizeof(hello) = 6 字节 —— 6 = 5 个字符 + 1 个终止符
//   strlen(hello) = 5 个字符 —— 不含终止符
//     hello[0] = 'h'  ASCII = 104
//     hello[1] = 'e'  ASCII = 101
//     hello[2] = 'l'  ASCII = 108
//     hello[3] = 'l'  ASCII = 108
//     hello[4] = 'o'  ASCII = 111
//     hello[5] = ''  ASCII = 0   <-- 这就是字符串结束符 '\0',ASCII 码 0
//   sizeof("") = 1,  strlen("") = 0
//   myStrlen(hello) = 5, myStrlenPtr(hello) = 5
//
//   ========== 第 2 部分: 必须预留终止符的空间 ==========
//   char word[6] = "hello": sizeof=6, strlen=5 —— 刚刚好
//   strlen(缺终止符数组) = 13 —— 越界扫进相邻数组才停下,正确值应为 5
//
//   ========== 第 3 部分: strlen 的 O(n) 本质与性能陷阱 ==========
//   payload 长度 52,其中空格 9 个
//
//   ========== 第 4 部分: strcpy 缓冲区溢出的真实后果 ==========
//   溢出前: guard = 0x11223344
//   溢出后: guard = 0x21646c72  <- 相邻变量被越界写入改写了!
//   buf[6] 只装下了: [hello ] —— 前 6 字节,连终止符都没放下
//   越界数据继续落进 rest 前 16 字节: [ this payload is] —— 相邻内存被一路改写
//   payload 前 12 字节: hello world!
//     -> 第 8~11 字节 'r','l','d','!' 恰好写进了 guard 的位置
//
//   ========== 第 5 部分: 编译器与 ASan 如何救你 ==========
//   safeCopy 结果: [hello world! th]  长度 15(被截断,但内存安全)
//
//   ========== 第 6 部分: strcat 的危险与 strncat 的正确用法 ==========
//   strcat 正确用法: [Hello, C string!] 长度 16
//   strncat 正确用法: [Hello world!] 长度 12
//
//   ========== 第 7 部分: gets 为什么被 C11 / C++17 移除 ==========
//
//   ========== 第 8 部分: 小结(真实数字) ==========
//   'hello' 需要 char[6]: 5 个字符 + 1 个 '\0'(ASCII 0)
//   strlen 复杂度 O(n);std::string::size() 是 O(1)(见 03 例程)
//   缓冲区溢出写入的字节会改写相邻内存: 本演示中 guard 从 0x11223344 变成 0x21646c72
//
//
// 输出逐行解析(教学核心):
//   1) "sizeof(hello) = 6 字节": sizeof 是编译期运算符,返回数组总字节数。
//      "hello" 用作数组初始化时,编译器自动分配 6 字节 = 5 个字符 + 1 个 '\0'。
//      这正是"存 hello 必须 char[6]"的出处: 数组多出的那一格,是给终止符的"房租"。
//   2) "strlen(hello) = 5": strlen 是运行期函数,从首地址逐字节扫描到 '\0' 为止,
//      返回值不含 '\0'。所以 sizeof 与 strlen 一个含终止符、一个不含;
//      一个编译期求值、一个运行期扫描 —— 对同一个 "hello",两者相差 1 是常态。
//   3) 逐字节打印 104/101/108/108/111/0: 前 5 个是 'h','e','l','l','o' 的 ASCII 码,
//      最后一个字节 ASCII 0 就是 '\0'。ASCII 0 是不可打印字符,所以 %c 处显示为空。
//      这一排数字直观证明: 字符串在内存里就是"一串普通字节 + 一个 0 收尾"。
//   4) 'sizeof("") = 1, strlen("") = 0': 空字符串也占 1 字节,那 1 字节就是 '\0'。
//      若误以为空串占 0 字节、分配 char[0],连终止符都没地方放(且 char[0] 非法)。
//   5) "myStrlen = 5, myStrlenPtr = 5": 手写两个版本与库函数结果一致,证明 strlen
//      原理就是"从首地址数到 '\0' 为止",复杂度 O(n);指针版本用 p - s 算出长度,
//      是"指针即地址"的经典应用(呼应 01-指针 文件夹)。
//   6) "char word[6] = \"hello\": sizeof=6, strlen=5 —— 刚刚好": 6 字节装 5 字符
//      + 1 终止符,不多不少。若写成 char[5],g++ 直接编译错误(见第 2 部分注释中
//      的实测 error: initializer-string for 'char [5]' is too long)。
//   7) "strlen(缺终止符数组) = 13": 数组 a 没有 '\0',strlen 继续往相邻内存扫,
//      直到扫过 b 的 8 个 'X' 才在 b[8] 遇到 '\0',所以 5 + 8 = 13。
//      正确值应为 5 —— 多出来的 8 个字节全是越界读到的"别人的数据"。
//      这就是缓冲区过读(over-read): 数据泄露类漏洞(如 2014 Heartbleed)的根源之一。
//   8) "payload 长度 52,其中空格 9 个": strlen 只扫一次 = O(n);若把 strlen 写进
//      循环条件(for 里每次比较 strlen(s4)),52 字符会触发 52 次完整扫描 ≈ O(n^2);
//      换成 100 万字符的字符串就是 10^12 次比较 —— 真实工程里常见的性能杀手。
//   9) 第 4 部分是核心证据:
//      "溢出前 guard = 0x11223344" -> "溢出后 guard = 0x21646c72":
//        0x21646c72 按小端拆成字节 = 72 6c 64 21,即 'r','l','d','!',
//        正好是 "hello world!" 的第 8~11 字节。strcpy 把 52 字符一路写下去:
//        buf[0..5] 装 "hello ",padding 被写 'w','o',guard 被写 'r','l','d','!'。
//        这就是"缓冲区溢出"的字面含义: 写入越过缓冲区边界,改写相邻内存。
//      "buf[6] 只装下了 [hello ]": 6 字节连 '\0' 都没放下,此刻 buf 甚至不是
//        合法 C 字符串(读它会继续越界)。
//      "rest 前 16 字节 [ this payload is]": 越界不是 1 字节,而是"差多少写多少",
//        本演示一共写了 53 字节(含 '\0'),超出目标容量 47 字节。
//      真实世界里,被改写的位置可能是返回地址/堆指针/权限标志,攻击者据此劫持控制流
//      —— 微软 MSRC 统计其 CVE 约 70% 与内存安全相关,越界写(CWE-787)常年位居
//      MITRE CWE Top 25 榜首。
//   10) "safeCopy 结果 [hello world! th] 长度 15": strncpy 最多拷 15 个字符再手动
//       补 '\0',缓冲区永远写不爆;代价是内容被截断 —— 工程原则: 安全 > 完整。
//   11) 第 6 部分: strcat 两次追加得 "Hello, C string!"(16 字符);strncat 追加得
//       "Hello world!"(12 字符)。追加本身安全,前提是调用者算对剩余容量:
//       容量 >= strlen(dst) + strlen(src) + 1;算错一步就是下一个溢出。
//   12) 第 7 部分(无输出,因为 gets 在 C++17 下根本编译不过): 标准库用"移除 API"
//       的方式强制淘汰危险函数 —— C11 移除 gets、C++17 移除 std::gets,
//       本机实测的编译错误原文已贴在注释里。
// ============================================================================
