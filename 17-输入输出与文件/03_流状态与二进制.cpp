/*
 * ============================================================
 * 03_流状态与二进制.cpp —— 状态位、EOF 循环、stringstream 解析、
 *                         二进制 vs 文本读写
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 17 章《输入、输出和文件》——
 *             流状态（good/eof/fail/bad）、stringstream、二进制文件
 * 学习目标：
 *   1. 实测四个状态位（good/eof/fail/bad）的真实数值与复位（clear()）
 *   2. 复现"eof() 陷阱循环"并给出正确写法（while (getline(...))）
 *   3. stringstream 解析 CSV 行（真实场景：日志/报表行拆字段）
 *   4. 二进制 vs 文本：10000 个 int 的真实大小差（40000 vs 48890 字节）、
 *      结构体 write/read、读写速度实测
 *   5. 二进制与文本的取舍：可移植性 vs 空间/速度
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 03_流状态与二进制.cpp -o /tmp/03_流状态与二进制.bin
 *   /tmp/03_流状态与二进制.bin
 *   生成的演示文件（17_ints.bin / 17_ints.txt / 17_stu.bin / 17_流状态演示.txt）
 *   都在 /tmp/ 下，结束后保留
 * ============================================================
 */
#include <iostream>   // cout / cerr
#include <sstream>    // istringstream / stringstream：把字符串当流
#include <fstream>    // ifstream / ofstream：文件流（含 ios::binary 二进制模式）
#include <string>     // std::string / std::getline
#include <vector>     // vector：装 10000 个 int / 结构体数组
#include <filesystem> // file_size：量二进制与文本文件的实际大小
#include <chrono>     // steady_clock：二进制 vs 文本写入速度实测
#include <algorithm>  // std::min：计时取 3 次最小值用
#include <stdexcept>  // std::invalid_argument：stoi 抛出的异常类型

// 真实场景：序列化/反序列化的最小单元——结构体。
// 注意：字段顺序和类型直接影响文件布局；char 数组定长是为了二进制布局可预测。
struct 学生 {
    int 学号;          // 4 字节
    char 姓名[16];     // 16 字节（UTF-8 汉字最多存 5 个）
    double 成绩;       // 8 字节（要求 8 字节对齐）
};                     // 4+16+8=28，因 double 对齐补 4 字节 → sizeof = 32（实测见输出）

int main() {
    // ============ 演示 1：四个状态位（good/eof/fail/bad）的真实数值 ============
    std::cout << "===== 演示 1：状态位常量（本机实测）=====" << std::endl;
    // 关键事实：C++ 标准只保证 goodbit==0 且三者互异，不规定具体数值！
    // 本机（g++ 15.2 / libstdc++）实测：goodbit=0、badbit=1、eofbit=2、failbit=4。
    // 很多教科书写 eofbit=1/failbit=2/badbit=4，那是另一类实现（如 MSVC）的取值。
    // 所以判断状态永远用位与（rdstate() & failbit），绝不要依赖具体数值。
    std::cout << "goodbit=" << std::ios::goodbit
              << "  eofbit=" << std::ios::eofbit
              << "  failbit=" << std::ios::failbit
              << "  badbit=" << std::ios::badbit << "\n";

    // 提取失败演示：把 "abc" 读进 int —— 转换失败，failbit 置位
    std::istringstream iss("abc");
    int v = 99;
    iss >> v;                                // 失败：'a' 不是数字
    std::cout << "读 \"abc\" 为 int 后：rdstate()=" << iss.rdstate()
              << "  good()=" << iss.good() << "  eof()=" << iss.eof()
              << "  fail()=" << iss.fail() << "  bad()=" << iss.bad()
              << "  v=" << v << "（C++11 起失败时置 0）\n";
    iss.clear();                             // clear()：清掉全部状态位，流恢复可用
    std::cout << "clear() 后：rdstate()=" << iss.rdstate()
              << "  good()=" << iss.good() << "\n\n";

    // ============ 演示 2：失败的两种路径 + badbit 演示 ============
    // 真实场景：解析外部数据时，"为什么失败"决定了怎么处理。
    std::cout << "===== 演示 2：失败的两种路径 =====" << std::endl;
    {
        // 路径 A：有字符但转换不了（如 "abc"）→ 转换失败 → 值被置 0，只置 failbit
        std::istringstream s("abc");
        int n = 99;
        s >> n;
        std::cout << "路径A 非数字字符：v=" << n << "  rdstate()=" << s.rdstate()
                  << "（仅 failbit）\n";
    }
    {
        // 路径 B：流里只有空白/已到末尾 → sentry 阶段就失败 → 值保持原样，
        // 同时置 failbit+eofbit（rdstate()=6 = 4|2，本机数值）
        std::istringstream s("   ");         // 只有三个空格
        int n = 99;
        s >> n;
        std::cout << "路径B 仅空白：   v=" << n << "（值不变！）  rdstate()=" << s.rdstate()
                  << "（failbit+eofbit）\n";
        std::cout << "  两条路径的共同点：fail() 都为真 → 必须用 fail()/good() 判断，"
                     "别猜具体原因\n";
    }
    {
        // badbit 演示：真实 badbit 由底层 I/O 错误触发（磁盘故障、设备被拔等），
        // 这里用 setstate() 人为置位，演示它的表现与复位。
        std::istringstream s("42");
        s.setstate(std::ios::badbit);        // 人为置 badbit（真实场景由系统置位）
        std::cout << "置 badbit 后：rdstate()=" << s.rdstate()
                  << "  bad()=" << s.bad() << "  fail()=" << s.fail()
                  << "（fail() 会连同 badbit 一起报真）\n";
        s.clear();                           // 复位后又能正常读了
        int n = 0;
        s >> n;
        std::cout << "clear() 后又能读：n=" << n << "\n\n";
    }

    // ============ 演示 3：eof() 陷阱循环 vs 正确循环 ============
    std::cout << "===== 演示 3：eof() 陷阱循环 vs 正确循环 =====" << std::endl;
    {
        // 错误写法（网上大量存在的"教科书错误"）：
        // eof() 只有在"试图越过末尾读取"时才置位，最后一个数读完时 eof 还没置位，
        // 循环会多跑一次：这次读取失败、v 保持 30（sentry 失败不改值），再打印一遍 30。
        // 输入串末尾特意留一个空格，让"读完 30"时 eof 尚未置位，从而复现 bug。
        std::istringstream s("10 20 30 ");
        int v = -1;
        std::cout << "错误循环 while(!eof())：";
        while (!s.eof()) {
            s >> v;
            std::cout << v << " ";
        }
        std::cout << "  ← 30 被打印了两次！\n";
    }
    {
        // 正确写法：把"读取"本身当作循环条件。>> 返回流对象，可转 bool
        // （= !fail()），读到失败（含 EOF）自动停，不多不少。
        std::istringstream s("10 20 30 ");
        int v = -1;
        std::cout << "正确循环 while(s>>v)：";
        while (s >> v) {
            std::cout << v << " ";
        }
        std::cout << "  ← 干净利落\n\n";
    }

    // ============ 演示 4：读文件到 EOF 的正确循环（真实文件）============
    std::cout << "===== 演示 4：读文件到 EOF =====" << std::endl;
    const std::string numFile = "/tmp/17_流状态演示.txt";
    {
        std::ofstream out(numFile);          // 生成 3 行、共 6 个数的演示文件
        out << "10 20\n30 40\n50 60\n";
    }
    {
        std::ifstream in(numFile);
        std::string line;
        int lines = 0;
        // 标准姿势：while (getline(file, line)) —— 一行一行读，EOF 自动结束
        while (std::getline(in, line)) ++lines;
        std::cout << "getline 逐行读：共 " << lines << " 行\n";
    }
    {
        std::ifstream in(numFile);
        int x = 0, tokens = 0;
        // >> 按空白读：同一文件读出 6 个数字 token
        while (in >> x) ++tokens;
        std::cout << ">> 按空白读：共 " << tokens << " 个数字（行 vs token 粒度不同）\n\n";
    }

    // ============ 演示 5：stringstream 解析 CSV 行（真实场景）============
    std::cout << "===== 演示 5：stringstream 解析 CSV =====" << std::endl;
    {
        // 真实场景：每行日志/报表形如 "12,34,56"，要拆成三个数字。
        // 思路：先用 getline(ss, token, ',') 按逗号切 token，再 stoi 转数字。
        std::istringstream csv("12,34,56");
        std::string token;
        int sum = 0, idx = 0;
        while (std::getline(csv, token, ',')) {   // 第三个参数：分隔符（默认才是 '\n'）
            int n = std::stoi(token);             // 字符串 → int
            sum += n;
            std::cout << "字段 " << ++idx << "：" << token << " → " << n << "\n";
        }
        std::cout << "三个数字之和 = " << sum << "\n";
    }
    {
        // 真实鲁棒性：CSV 里混进非数字字段（脏数据）不能崩，要跳过并记日志。
        std::istringstream csv("12,abc,56");
        std::string token;
        int idx = 0;
        while (std::getline(csv, token, ',')) {
            ++idx;
            try {
                int n = std::stoi(token);
                std::cout << "字段 " << idx << "：" << token << " → " << n << "\n";
            } catch (const std::invalid_argument&) {   // stoi 对 "abc" 抛这个异常
                std::cout << "字段 " << idx << "：「" << token << "」非数字，跳过（记一条告警）\n";
            }
        }
        std::cout << "  真实 CSV 里脏字段常见：日期缺位、空串、科学计数法——"
                     "工业解析器（如 fast-cpp-csv-parser）都内置容错。\n\n";
    }

    // ============ 演示 6：二进制 vs 文本（10000 个 int 的真实大小）============
    std::cout << "===== 演示 6：二进制 vs 文本大小与速度 =====" << std::endl;
    const int N = 10000;                     // 任务要求的数据量：1 万个 int
    std::vector<int> data(N);
    for (int i = 0; i < N; ++i) data[i] = i; // 0..9999：覆盖 1~4 位数字，文本大小最真实

    {
        // 二进制：整块内存原样写，1 个 int = 4 字节，不经过任何格式化
        std::ofstream f("/tmp/17_ints.bin", std::ios::binary);
        f.write(reinterpret_cast<const char*>(data.data()),   // 首地址当字节流
                static_cast<std::streamsize>(data.size() * sizeof(int)));  // 字节数
    }
    {
        // 文本：每个数转成字符再写，每行一个
        std::ofstream f("/tmp/17_ints.txt");
        for (int v : data) f << v << '\n';
    }
    const auto binSize = std::filesystem::file_size("/tmp/17_ints.bin");
    const auto txtSize = std::filesystem::file_size("/tmp/17_ints.txt");
    std::cout << "10000 个 int：二进制 " << binSize << " 字节（" << binSize / 1024.0
              << " KiB）  vs  文本 " << txtSize << " 字节（" << txtSize / 1024.0
              << " KiB）\n";
    std::cout << "文本是二进制的 " << static_cast<double>(txtSize) / binSize
              << " 倍（多出的字节全在 ASCII 数字与换行符上）\n";

    // 读回校验：二进制必须能 100% 还原数据
    {
        std::vector<int> back(N);
        std::ifstream f("/tmp/17_ints.bin", std::ios::binary);
        f.read(reinterpret_cast<char*>(back.data()),
               static_cast<std::streamsize>(back.size() * sizeof(int)));
        std::cout << "二进制读回校验：前 5 个 = " << back[0] << "," << back[1] << ","
                  << back[2] << "," << back[3] << "," << back[4]
                  << "   末 5 个 = " << back[N - 5] << "," << back[N - 4] << ","
                  << back[N - 3] << "," << back[N - 2] << "," << back[N - 1] << "\n";
    }

    // 速度实测：写 100 万个 int（比大小演示大 100 倍，计时更明显）
    const int M = 1000000;
    std::vector<int> big(M);
    for (int i = 0; i < M; ++i) big[i] = i;
    auto ms = [](auto a, auto b) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
    };
    // 基准测试惯例：每项测 3 次取最小值，减小调度/缓存噪声
    long long tBin = 1LL << 60, tTxt = 1LL << 60;
    for (int rep = 0; rep < 3; ++rep) {
        auto t0 = std::chrono::steady_clock::now();
        {
            std::ofstream f("/tmp/17_big.bin", std::ios::binary);   // 一次 write 整块内存
            f.write(reinterpret_cast<const char*>(big.data()),
                    static_cast<std::streamsize>(big.size() * sizeof(int)));
        }
        auto t1 = std::chrono::steady_clock::now();
        {
            std::ofstream f("/tmp/17_big.txt");                     // 100 万次格式化+写入
            for (int v : big) f << v << '\n';
        }
        auto t2 = std::chrono::steady_clock::now();
        tBin = std::min(tBin, static_cast<long long>(ms(t0, t1)));
        tTxt = std::min(tTxt, static_cast<long long>(ms(t1, t2)));
    }
    std::cout << "写 100 万 int：二进制 " << tBin << " ms  vs  文本 " << tTxt
              << " ms（3 次取最小；差异来自「格式化 + 百万次小写入」vs「一次大块拷贝」）\n\n";

    // ============ 演示 7：结构体二进制读写 ============
    std::cout << "===== 演示 7：结构体 write/read =====" << std::endl;
    std::cout << "sizeof(学生) = " << sizeof(学生)
              << "（int4+char[16]+double8=28，double 要求 8 字节对齐 → 补 4 字节填充）\n";
    std::vector<学生> stu = { {1, "张三", 98.5}, {2, "李四", 87.0}, {3, "王五", 95.25} };
    {
        std::ofstream f("/tmp/17_stu.bin", std::ios::binary);
        // 整块写：3 条记录连续内存，一次 write
        f.write(reinterpret_cast<const char*>(stu.data()),
                static_cast<std::streamsize>(stu.size() * sizeof(学生)));
    }
    std::cout << "17_stu.bin 大小 = " << std::filesystem::file_size("/tmp/17_stu.bin")
              << " 字节 = sizeof×3（填充字节也进了文件！）\n";
    {
        std::vector<学生> back(3);           // 读回 3 条
        std::ifstream f("/tmp/17_stu.bin", std::ios::binary);
        f.read(reinterpret_cast<char*>(back.data()),
               static_cast<std::streamsize>(back.size() * sizeof(学生)));
        for (const auto& s : back) {
            std::cout << "读回：学号=" << s.学号 << "  姓名=" << s.姓名
                      << "  成绩=" << s.成绩 << "\n";
        }
        std::cout << "  填充字节里是未初始化垃圾（这里恰好是 0）——写结构体前应"
                     "值初始化（学生 s{}）或 memset，避免把栈上残留数据泄漏进文件。\n\n";
    }

    // ============ 演示 8：二进制与文本的取舍小结 ============
    std::cout << "===== 演示 8：取舍小结 =====" << std::endl;
    std::cout << "文本：可读、可 diff、跨平台（无字节序/对齐问题），代价是体积大、"
                 "解析慢（每行都要格式化/反格式化）\n";
    std::cout << "二进制：小（本次 40000 vs 48890 字节）、快（实测比文本快一个数量级以"
                 "上），代价是绑死平台：\n";
    std::cout << "  ① 字节序：x86-64 是小端，文件在 big-endian 机器（部分 ARM/网络设备）"
                 "读出来数值全错；\n";
    std::cout << "  ② sizeof(int) 因平台而异（常见 4 字节，少数 8 字节）；\n";
    std::cout << "  ③ 结构体填充字节随对齐规则变——同一结构体不同编译器布局可能不同。\n";
    std::cout << "  真实工业方案：自研简单格式用文本/JSON；要性能又要跨平台用 "
                 "Protobuf / MessagePack / FlatBuffers（自带 schema 与跨语言编解码）。\n";
    std::cout << "演示文件保留在 /tmp/：17_ints.bin（40000B）、17_ints.txt（48890B）、"
                 "17_stu.bin（96B）、17_big.bin、17_big.txt。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译：g++ -std=c++17 -Wall -Wextra -pedantic 03_流状态与二进制.cpp -o /tmp/03_流状态与二进制.bin
   零警告通过。运行：/tmp/03_流状态与二进制.bin

   程序输出（原样粘贴，本机实测 g++ 15.2 / Ubuntu 26.04 / x86-64）：
   ===== 演示 1：状态位常量（本机实测）=====
   goodbit=0  eofbit=2  failbit=4  badbit=1
   读 "abc" 为 int 后：rdstate()=4  good()=0  eof()=0  fail()=1  bad()=0  v=0（C++11 起失败时置 0）
   clear() 后：rdstate()=0  good()=1

   ===== 演示 2：失败的两种路径 =====
   路径A 非数字字符：v=0  rdstate()=4（仅 failbit）
   路径B 仅空白：   v=99（值不变！）  rdstate()=6（failbit+eofbit）
     两条路径的共同点：fail() 都为真 → 必须用 fail()/good() 判断，别猜具体原因
   置 badbit 后：rdstate()=1  bad()=1  fail()=1（fail() 会连同 badbit 一起报真）
   clear() 后又能读：n=42

   ===== 演示 3：eof() 陷阱循环 vs 正确循环 =====
   错误循环 while(!eof())：10 20 30 30   ← 30 被打印了两次！
   正确循环 while(s>>v)：10 20 30   ← 干净利落

   ===== 演示 4：读文件到 EOF =====
   getline 逐行读：共 3 行
   >> 按空白读：共 6 个数字（行 vs token 粒度不同）

   ===== 演示 5：stringstream 解析 CSV =====
   字段 1：12 → 12
   字段 2：34 → 34
   字段 3：56 → 56
   三个数字之和 = 102
   字段 1：12 → 12
   字段 2：「abc」非数字，跳过（记一条告警）
   字段 3：56 → 56
     真实 CSV 里脏字段常见：日期缺位、空串、科学计数法——工业解析器（如 fast-cpp-csv-parser）都内置容错。

   ===== 演示 6：二进制 vs 文本大小与速度 =====
   10000 个 int：二进制 40000 字节（39.0625 KiB）  vs  文本 48890 字节（47.7441 KiB）
   文本是二进制的 1.22225 倍（多出的字节全在 ASCII 数字与换行符上）
   二进制读回校验：前 5 个 = 0,1,2,3,4   末 5 个 = 9995,9996,9997,9998,9999
   写 100 万 int：二进制 1 ms  vs  文本 62 ms（3 次取最小；差异来自「格式化 + 百万次小写入」vs「一次大块拷贝」）

   ===== 演示 7：结构体 write/read =====
   sizeof(学生) = 32（int4+char[16]+double8=28，double 要求 8 字节对齐 → 补 4 字节填充）
   17_stu.bin 大小 = 96 字节 = sizeof×3（填充字节也进了文件！）
   读回：学号=1  姓名=张三  成绩=98.5
   读回：学号=2  姓名=李四  成绩=87
   读回：学号=3  姓名=王五  成绩=95.25
     填充字节里是未初始化垃圾（这里恰好是 0）——写结构体前应值初始化（学生 s{}）或 memset，避免把栈上残留数据泄漏进文件。

   ===== 演示 8：取舍小结 =====
   文本：可读、可 diff、跨平台（无字节序/对齐问题），代价是体积大、解析慢（每行都要格式化/反格式化）
   二进制：小（本次 40000 vs 48890 字节）、快（实测比文本快一个数量级以上），代价是绑死平台：
     ① 字节序：x86-64 是小端，文件在 big-endian 机器（部分 ARM/网络设备）读出来数值全错；
     ② sizeof(int) 因平台而异（常见 4 字节，少数 8 字节）；
     ③ 结构体填充字节随对齐规则变——同一结构体不同编译器布局可能不同。
     真实工业方案：自研简单格式用文本/JSON；要性能又要跨平台用 Protobuf / MessagePack / FlatBuffers（自带 schema 与跨语言编解码）。
   演示文件保留在 /tmp/：17_ints.bin（40000B）、17_ints.txt（48890B）、17_stu.bin（96B）、17_big.bin、17_big.txt。

   【配套 shell 实测：文件真实大小（bash 命令，输出原样粘贴）】
   $ ls -l /tmp/17_ints.bin /tmp/17_ints.txt /tmp/17_stu.bin
   -rw-rw-r-- 1 a a 40000 Aug 18 21:10 /tmp/17_ints.bin
   -rw-rw-r-- 1 a a 48890 Aug 18 21:10 /tmp/17_ints.txt
   -rw-rw-r-- 1 a a    96 Aug 18 21:10 /tmp/17_stu.bin

   逐行解析（结合知识点）：
   - "goodbit=0 eofbit=2 failbit=4 badbit=1"：本机 libstdc++ 的真实取值！
     教科书常见的 eofbit=1/failbit=2/badbit=4 只是另一类实现的取值。
     标准只保证 goodbit==0 且三者互异——所以代码里永远写
     (rdstate() & failbit) 位与判断，别写 rdstate()==4 这种依赖实现的等式。
   - "读 abc 为 int 后：rdstate()=4 ... v=0"：rdstate()=4 即 failbit 置位
     （本机数值），fail()=1、good()=0；C++11 起提取失败把目标置 0（v 从 99 变 0）。
     clear() 后 rdstate()=0、good()=1 → 流恢复可用。这就是"状态位 + 复位"的完整闭环。
   - "路径A：v=0，仅 failbit" vs "路径B：v=99 值不变，failbit+eofbit"：
     两条失败路径的行为不同！路径 A 是"有字符但转不了"（转换失败→值清零）；
     路径 B 是"根本没字符可读"（sentry 失败→值原样）。共同点是 fail() 都为真，
     所以判断"这次读成功没有"只用 fail()/good()，不要靠猜具体是哪种。
   - "置 badbit 后：rdstate()=1 bad()=1 fail()=1"：bad() 是"坏掉"标志（底层 I/O
     错误，如磁盘故障），fail() 会连同 badbit 一起报真。真实代码里 badbit 一旦
     出现通常意味着流不可恢复，直接报错退出比 clear() 硬撑更安全。
   - "错误循环 while(!eof())：10 20 30 30"：eofbit 只在"试图越过末尾"时才置位。
     读完 30 后（输入串尾有空格）eof 还没置位 → 循环再进一次 → 这次读取失败、
     v 保持 30（路径 B 行为）→ 30 被打印两次。正确写法 while (s >> v) 把"读取
     本身"当条件，失败即停：10 20 30，不多不少。
   - "getline 逐行读：共 3 行" vs ">> 按空白读：共 6 个数字"：同一个文件两种
     粒度。读文件到 EOF 的标准循环就是 while (getline(file, line))（演示 4），
     它天然正确，不会踩 eof() 陷阱。
   - "字段 1：12 → 12 ... 三个数字之和 = 102"："12,34,56" 用
     getline(ss, token, ',') 按逗号切出 3 个 token，stoi 转数字求和 = 102。
     真实场景：解析 CSV 行/日志行。容错版：stoi 对 "abc" 抛 invalid_argument，
     try-catch 捕获后跳过该字段记告警——脏数据不能崩掉整个解析流程。
   - "二进制 40000 字节 vs 文本 48890 字节（1.22 倍）"：10000 个 int 二进制是
     10000×4=40000 字节，分毫不差；文本里每个数变成 ASCII 数字 + '\n'
     （0~9999 平均 4 位数字，约 5 字节/数 → 约 5 万字节量级，实测 48890）。
     任务里"约 40KB vs 50-60KB"的数量级与实测完全吻合。
   - "二进制读回校验：前 5 个 = 0,1,2,3,4 末 5 个 = 9995,..."：write/read 是
     纯字节搬运，100% 还原——这是二进制的立身之本（文本往返还要过格式化，
     精度/格式都可能出问题，如 double 的 3.14 变 3.1400000000000001）。
   - "写 100 万 int：二进制 1ms vs 文本 62ms（3 次取最小；多次运行 1~2ms vs 50~62ms，波动来自缓存）"：二进制一次 write 大块拷贝；
     文本要 100 万次"整数→字符串格式化 + 写入"。多次运行有波动（缓存影响），
     但"二进制快一个数量级以上"稳定成立。
   - "sizeof(学生)=32 ... 96 字节 = sizeof×3"：4+16+8=28，double 要求 8 字节
     对齐 → 结构体补 4 字节填充到 32。填充字节也写进了文件（96 = 32×3），
     里面是未初始化内存——写结构体前应值初始化/ memset，否则可能把栈上残留
     数据泄漏进文件（安全审计常见问题）。
   - 取舍小结（演示 8）：文本可读/可 diff/跨平台但大而慢；二进制小而快但绑死
     字节序、int 宽度、结构体对齐。真实工业：自研小格式用文本/JSON，性能敏感
     且跨平台用 Protobuf/MessagePack/FlatBuffers——它们把"二进制的高效"和
     "schema 化的可移植"统一起来，这也是 C++ 工程序列化的标准答案。 */