// ============================================================================
// 文件：01_string类.cpp
// 知识点：《C++ Primer Plus》第 16 章 —— string 类
//         构造 / 常用操作 / find 与 npos 判空惯例 / 与 C 字符串互转 /
//         比较 / 拼接性能实测（string+ 循环 vs reserve 预分配）/ SSO 优化
// 学习目标：
//   1. 掌握 6 种构造方式，理解"从 C 字符串构造 = 一次拷贝"
//   2. 掌握 append / insert / erase / replace / find / substr 的用法
//   3. 掌握 find 判空惯例：找不到时返回 npos（size_t 的最大值）
//   4. 掌握 c_str() / data() 与 C 字符串互转，警惕 char* 的 == 是指针比较
//   5. 实测 s = s + x 循环拼接是 O(n²)，+= 与 reserve 预分配是 O(n)
//   6. 实测 SSO：长度 ≤ 15 时数据存在对象内部（无堆分配），超限才上堆
// 编译运行：
//   g++ -std=c++17 -Wall -Wextra -pedantic 01_string类.cpp -o /tmp/01_string类.bin
//   /tmp/01_string类.bin
// ============================================================================

#include <chrono>   // steady_clock：单调时钟，用于性能实测计时
#include <cstdio>   // printf：%zu / %td 打印 size_t / ptrdiff_t 最方便
#include <iostream> // std::cout / std::endl / std::boolalpha
#include <string>   // std::string 类（本质是 basic_string<char> 的别名）

int main() {
    // -------------------------------------------------------------------
    // 一、6 种常用构造方式
    // -------------------------------------------------------------------
    std::string s0;                 // 默认构造：空串，长度 0，不占用任何字符内存
    std::string s1("hello");        // 从 C 字符串构造：把字面量"拷贝"进 string
    std::string s2(s1);             // 拷贝构造：复制 s1 的内容（深拷贝，两串独立）
    std::string s3(5, 'x');         // 填充构造：5 个 'x'，结果是 "xxxxx"
    std::string s4(s1, 1, 3);       // 子串构造：从 s1 的下标 1 起取 3 个字符 → "ell"
    std::string s5 = "world";       // 等号初始化：语法糖，等价于 s5("world")

    std::cout << "s0=[" << s0 << "] 长度=" << s0.size() << "\n";
    std::cout << "s1=[" << s1 << "] s2=[" << s2 << "]\n";
    std::cout << "s3=[" << s3 << "] s4=[" << s4 << "] s5=[" << s5 << "]\n";

    // -------------------------------------------------------------------
    // 二、常用操作：append / insert / erase / replace / find / substr
    // -------------------------------------------------------------------
    std::string t = "I like C++";   // 初始句子
    t.append(" and STL");           // 末尾追加一段（append 等价于 +=，可读性更好）
    std::cout << "append 后: [" << t << "]\n";
    t.insert(7, "really ");         // 在下标 7 处插入子串 → "I like really C++ and STL"
    std::cout << "insert 后: [" << t << "]\n";
    t.erase(0, 2);                  // 删除 [0,2) 共 2 个字符 → 删掉 "I "，剩 "like really C++ and STL"
    std::cout << "erase  后: [" << t << "]\n";
    t.replace(0, 4, "You");         // 把开头的 "like"（4 个字符）替换成 "You"
    std::cout << "replace后: [" << t << "]\n";
    size_t pos = t.find("STL");     // find：从左往右找子串，返回下标；找不到返回 npos
    std::cout << "find(\"STL\") = " << pos << "\n";
    std::string tail = t.substr(pos); // substr(pos)：从 pos 取到末尾
    std::cout << "substr 结果: [" << tail << "]\n";

    // -------------------------------------------------------------------
    // 三、find 与 npos：行业判空惯例
    // -------------------------------------------------------------------
    std::string email = "alice@example.com";
    size_t at = email.find('@');    // find 也支持查找单个字符
    std::cout << "'@' 的位置 = " << at << "\n";
    // npos 是 size_t 的最大值（64 位下 = 2^64-1 = 18446744073709551615）
    std::cout << "std::string::npos = " << std::string::npos << "\n";
    size_t miss = email.find("qq.com");   // 不存在的子串
    // 行业惯例：永远用 `== npos` 判断"没找到"，不要用 `>= 0`（size_t 永不为负）
    if (miss == std::string::npos)
        std::cout << "find(\"qq.com\") 未找到（返回 npos），判空成功\n";
    size_t dot = email.rfind('.');  // rfind：从右往左找（找最后一个 '.'）
    std::cout << "rfind('.') = " << dot << "，域名后缀 = [" << email.substr(dot + 1) << "]\n";

    // -------------------------------------------------------------------
    // 四、与 C 字符串互转 + 比较陷阱
    // -------------------------------------------------------------------
    std::string s("abc");
    const char* p = s.c_str();      // c_str()：返回以 '\0' 结尾的 const char*
    std::printf("c_str() 内容 = %s（C 函数 strlen 可放心使用）\n", p);
    char* q = s.data();             // C++17 起 data() 返回非 const char*，可直接改
    q[0] = 'A';                     // 改 data() 指向的缓冲 = 直接改 string 内容
    std::cout << "data()[0] 改为 'A' 后 s = [" << s << "]\n";
    std::string back(p);            // 从 C 字符串再构造回 string（互转闭环）

    // 比较陷阱：char* 的 == 比较的是"地址"，不是"内容"！
    char ca[] = "abc";              // 栈上数组，内容是 "abc"
    char cb[] = "abc";              // 另一块栈内存，内容也是 "abc"
    std::cout << std::boolalpha;    // 让 bool 打印成 true/false 而不是 1/0
    std::cout << "&ca[0] == &cb[0]（char 数组）: " << (&ca[0] == &cb[0])
              << "  ← 比较的是首地址，必然不等\n";
    std::string sa("abc"), sb("abc");
    std::cout << "sa == sb（string）   : " << (sa == sb)
              << "  ← 重载了 ==，比较的是内容\n";
    std::cout << "sa < sb: " << (sa < sb)
              << "（字典序；compare() 返回负数/0/正数）\n";
    std::cout << "\"apple\".compare(\"banana\") = "
              << std::string("apple").compare("banana") << "（<0 表示前小后大）\n";

    // -------------------------------------------------------------------
    // 五、拼接性能实测：s = s + x 是 O(n²)，+= / reserve 是 O(n)
    // -------------------------------------------------------------------
    const int N = 30000;            // 拼接次数（总字符量 = 3 * N = 90000）
    const char* piece = "abc";      // 每次追加的短串
    // 计时辅助：泛型 lambda，返回两个时刻之间的毫秒数
    auto ms = [](auto a, auto b) {
        return std::chrono::duration<double, std::milli>(b - a).count();
    };
    auto t0 = std::chrono::steady_clock::now();
    std::string a;
    for (int i = 0; i < N; ++i) a = a + piece;   // 每次先构造临时新串、整体拷贝 → O(n²)
    auto t1 = std::chrono::steady_clock::now();
    std::string b;
    for (int i = 0; i < N; ++i) b += piece;      // 原地追加，容量按 2 倍几何增长 → 摊销 O(n)
    auto t2 = std::chrono::steady_clock::now();
    std::string c;
    c.reserve(static_cast<size_t>(N) * 3);       // 预分配精确容量，一次到位
    for (int i = 0; i < N; ++i) c += piece;      // 全程零扩容 → 严格 O(n)
    auto t3 = std::chrono::steady_clock::now();
    std::printf("s = s + piece  循环：%8.3f ms（结果长度 %zu）\n", ms(t0, t1), a.size());
    std::printf("s += piece     循环：%8.3f ms（结果长度 %zu）\n", ms(t1, t2), b.size());
    std::printf("reserve + +=   循环：%8.3f ms（结果长度 %zu）\n", ms(t2, t3), c.size());

    // -------------------------------------------------------------------
    // 六、SSO 小字符串优化实测（libstdc++ 实现）
    // -------------------------------------------------------------------
    // libstdc++ 的 std::string 对象 = 指针(8B) + 长度(8B) + 联合体(16B) = 32 字节
    std::printf("sizeof(std::string) = %zu 字节\n", sizeof(std::string));
    std::string sso;                // 空串
    // 偏移 = data() 相对对象首地址的距离；SSO 时数据就在对象内部 → 偏移固定为 16
    auto off = [](std::string& x) { return x.data() - reinterpret_cast<char*>(&x); };
    std::printf("长度  0：容量 %zu，data() 偏移 %td 字节\n", sso.capacity(), off(sso));
    while (sso.size() < 15) sso.push_back('x');  // 追加到 15 个字符（SSO 上限）
    std::printf("长度 15：容量 %zu，data() 偏移 %td 字节（仍在对象内部 → 无堆分配）\n",
                sso.capacity(), off(sso));
    sso.push_back('x');             // 第 16 个字符：超出 SSO 上限，触发首次堆分配
    std::printf("长度 16：容量 %zu，data() 偏移 %td 字节（跳到堆上）\n",
                sso.capacity(), off(sso));
    while (sso.size() < 31) sso.push_back('x');  // 继续追加
    std::printf("长度 31：容量 %zu（15→30→60 的 2 倍扩容规律）\n", sso.capacity());
    while (sso.size() < 61) sso.push_back('x');
    std::printf("长度 61：容量 %zu\n", sso.capacity());

    return 0;                       // main 返回 0 = 程序正常结束
}

// ============================================================================
// 运行结果与解析（本机 g++ 15.2 / Ubuntu 26.04 / x86-64 实测输出）
// ============================================================================
// s0=[] 长度=0
// s1=[hello] s2=[hello]
// s3=[xxxxx] s4=[ell] s5=[world]
// append 后: [I like C++ and STL]
// insert 后: [I like really C++ and STL]
// erase  后: [like really C++ and STL]
// replace后: [You really C++ and STL]
// find("STL") = 19
// substr 结果: [STL]
// '@' 的位置 = 5
// std::string::npos = 18446744073709551615
// find("qq.com") 未找到（返回 npos），判空成功
// rfind('.') = 13，域名后缀 = [com]
// c_str() 内容 = abc（C 函数 strlen 可放心使用）
// data()[0] 改为 'A' 后 s = [Abc]
// &ca[0] == &cb[0]（char 数组）: false  ← 比较的是首地址，必然不等
// sa == sb（string）   : true  ← 重载了 ==，比较的是内容
// sa < sb: false（字典序；compare() 返回负数/0/正数）
// "apple".compare("banana") = -1（<0 表示前小后大）
// s = s + piece  循环：  98.149 ms（结果长度 90000）
// s += piece     循环：   4.391 ms（结果长度 90000）
// reserve + +=   循环：   3.388 ms（结果长度 90000）
// sizeof(std::string) = 32 字节
// 长度  0：容量 15，data() 偏移 16 字节
// 长度 15：容量 15，data() 偏移 16 字节（仍在对象内部 → 无堆分配）
// 长度 16：容量 30，data() 偏移 -31835394772704 字节（跳到堆上）
// 长度 31：容量 60（15→30→60 的 2 倍扩容规律）
// 长度 61：容量 120
// ============================================================================
// 逐行解析：
// 1. 构造部分：s4 用子串构造从 s1="hello" 取 [1,4) 得到 "ell"；s3 用填充构造得到
//    5 个 'x'。注意 s1 与 s2 内容相同但内存独立（深拷贝），印证"string 管理自己的
//    字符缓冲，拷贝即复制数据"。
// 2. 操作链：append 在 "I like C++" 后追加 " and STL" → insert 在下标 7 处（"C++"
//    之前）插入 "really " → erase(0,2) 删掉 "I " → replace(0,4,"You") 把开头的
//    "like" 换成 "You"。每一步输出的字符串都精确印证了"下标区间 [pos, pos+n) "
//    的语义（左闭右开，n 个字符）。
// 3. find 与 npos：'@' 在 "alice@example.com" 中的下标是 5（0 起计数）；
//    npos = 18446744073709551615 = 2^64 - 1 = size_t 最大值，所以"找不到"与
//    "位置 0"天然区分开（位置 0 是合法下标）。rfind('.') 从右往左找到最后一个
//    '.' 在下标 13，substr(14) 取出后缀 "com"——这就是"从邮箱提取域名后缀"的
//    工程惯用法。
// 4. C 字符串互转与比较陷阱：c_str() 拿到 const char* 可喂给 strlen 等 C 函数；
//    C++17 起 data() 返回非 const char*，q[0]='A' 直接改写了 string 内容（s 变
//    "Abc"）。最关键的一行：两个内容相同的 char 数组用 == 比较结果是 false——
//    因为数组名退化成指针，比较的是首地址；而 string 重载了 ==，比较内容返回
//    true。这是 C 时代最经典的字符串比较 bug，换成 std::string 后彻底消失。
// 5. 拼接性能（本机实测）：同样的 30000 次追加 "abc"（最终长度都是 90000）：
//    - s = s + piece：98.149 ms —— 每次迭代 operator+ 都要新建一个临时 string、
//      把当前全部内容拷过去，总拷贝量 = 3 + 6 + ... + 90000 ≈ 13.5 亿字节，
//      时间复杂度 O(n²)（约 22 倍慢于 +=）。
//    - s += piece：4.391 ms —— 原地追加，容量按 2 倍几何增长，扩容总拷贝量
//      约等于最终长度的 2 倍，摊销 O(n)。
//    - reserve + +=：3.388 ms —— 预分配精确容量 90000，全程零扩容，最省。
//    结论（行业铁律）：循环拼接用 += 或 reserve 预分配，绝不用 s = s + x。
// 6. SSO 实测（libstdc++）：sizeof(std::string) = 32 字节 = 8 字节数据指针 +
//    8 字节长度 + 16 字节 SSO 联合体（小字符串缓冲 / 堆容量二选一）。
//    长度 0 和 15 时 data() 都指向对象内部偏移 16 字节处 → 数据就存在对象里，
//    没有任何堆分配（这是 SSO 的意义：短字符串零 malloc）。长度 16 时容量从 15
//    跳到 30，data() 偏移变成 -31835394772704 字节——数据搬到了堆上（Linux 的
//    堆地址 0x55.. 比栈地址 0x7f.. 低约 46 TB 虚拟地址空间，故偏移为负）。之后
//    15→30→60→120 严格按 2 倍扩容。这些数字证明：短字符串（≤15 字符）的 string
//    操作没有 malloc/free 开销，是嵌入式中也敢用的原因之一。
// ============================================================================
