// ============================================================================
// 文件名: 03_字符串输入与安全.cpp
// 知识点: 《C++ Primer Plus》第 4 章 —— 字符串输入与安全
//         —— cin >> 遇空白停止的坑、cin.getline / cin.get 的用法与区别、
//            istringstream 结构化读取、以及 std::string 的安全对比(承上启下)
// 学习目标:
//   1. 踩一遍 "cin >> 只读到第一个词" 的经典坑,理解提取运算符的空白规则
//   2. 分清 cin.getline(buf, n)(消费 '\n')与 cin.get(buf, n)(留下 '\n')的区别,
//      以及 >> 与 getline 混用时换行残留的坑与 ignore() 修复
//   3. 学会用 std::istringstream 把"文本行"解析成结构化数据(CSV/数值),
//      以及流状态 fail() 的失败处理
//   4. 对比 C 风格(char 数组)与 std::string 做同一个任务的安全差异,
//      为第 16 文件夹 "16-string与STL" 埋下伏笔
// 编译运行(必须零警告,无交互输入):
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_字符串输入与安全.cpp -o /tmp/03_字符串输入与安全.bin
//   /tmp/03_字符串输入与安全.bin
// 环境: g++ 15.2 / Ubuntu 26.04 / x86-64
// ============================================================================

#include <iostream>   // std::cin / std::cout / std::endl / std::streambuf
#include <sstream>    // std::istringstream: 把字符串当作输入流
#include <string>     // std::string / std::getline / std::stoi / std::stod

// 教学技巧: 把 cin 的输入源临时"重定向"到 istringstream。
// 这样"键盘输入"就变成程序里写死的字符串,无需交互即可精确演示 cin 的行为;
// 这是测试领域真实在用的手法(用流缓冲替换 stdin)。真实业务代码不需要这行。
// 注意: std::cin.rdbuf() 可以换掉 cin 背后的流缓冲,返回旧缓冲用于事后恢复。
std::streambuf* savedCin = nullptr;      // 保存原始 cin 缓冲(全局,最后恢复)

// 把 cin 切换到一段新的"假输入"
void fakeInput(const std::string& text) {
    static std::istringstream current;   // 静态对象,生命周期覆盖整个 main
    current.str(text);                   // 重置流内容(同时清空状态位)
    std::cin.rdbuf(current.rdbuf());     // cin 现在从 current 读取
}

// ============================================================================
// 主程序
// ============================================================================
int main() {
    savedCin = std::cin.rdbuf();         // 记住真正的 stdin 缓冲,结尾要还回去

    std::cout << "========== 场景 1: cin >> 遇空白停止的坑 ==========\n";
    {
        fakeInput("Zhang San 25\n");     // 模拟用户在键盘输入了 "Zhang San 25" 回车
        char name[32];                   // 固定缓冲区(教学用;真实场景见最后 std::string)
        std::cin >> name;                // >> 跳过前导空白,从 'Z' 开始读,遇空格停
        std::cout << "第 1 次 >>: [" << name << "]\n";   // 只得到 "Zhang"
        std::cin >> name;                // 流里剩 " San 25\n";>> 自动跳过空格
        std::cout << "第 2 次 >>: [" << name << "]\n";   // 得到 "San"
        int age = 0;                     // 数字同样按空白分隔
        std::cin >> age;                 // 读到 25
        std::cout << "第 3 次 >>: age = " << age << "\n";
        // 坑: 想读一整行 "Zhang San 25" 做姓名,结果 name 只拿到 "Zhang",
        // 剩下的 " San 25\n" 还留在流里,会污染后续任何读取 —— 这就是
        // "cin >> 遇空白停止": 空白字符本身被留下(只有 >> 自己会在下次跳过它)。
    }

    std::cout << "\n========== 场景 2: getline 与 get 的区别 ==========\n";
    {
        fakeInput("Hello C++\nWorld\n"); // 两行输入
        char buf[32];                    // 目标缓冲区
        std::cin.getline(buf, 32);       // getline(buf,n): 读到 '\n' 为止,并消费掉 '\n'
        std::cout << "getline 第 1 行: [" << buf << "]\n";
        std::cin.getline(buf, 32);       // '\n' 已被消费,下一行直接就是 "World"
        std::cout << "getline 第 2 行: [" << buf << "]\n";
        // 结论: getline 把行结束符 '\n' 从流里"吃掉",适合逐行读取。
    }
    {
        fakeInput("Hello C++\nWorld\n"); // 同样的两行输入
        char buf[32];
        std::cin.get(buf, 32);           // get(buf,n): 读到 '\n' 为止,但 '\n' 留在流里!
        std::cout << "get 第 1 行:   [" << buf << "]\n";
        int next = std::cin.peek();      // 偷看下一个字符而不取走
        std::cout << "get 之后流里第一个字符: '" << static_cast<char>(next)
                  << "' (ASCII " << next << ")\n";      // 就是 '\n'(ASCII 10)
        std::cin.get(buf, 32);           // 流里第一个字符是 '\n',立即读到空串
        std::cout << "get 第 2 行:   [" << buf << "]  <- 读到空串,经典坑!\n";
        // 结论: get(buf,n) 把 '\n' 留在流里,紧接着再 get 会立刻读到空行。
        // 这正是《C++ Primer Plus》第 4 章强调的: 混用前必须想清楚换行符去哪了。
    }
    {
        fakeInput("Hello C++\nWorld\n"); // 修复演示
        char buf[32];
        std::cin.get(buf, 32);           // 先读第一行
        std::cin.get();                  // 无参 get(): 读走并丢弃一个字符(这里就是 '\n')
        std::cin.get(buf, 32);           // 这次能正常读到 "World"
        std::cout << "修复后 get 第 2 行: [" << buf << "]\n";
    }

    std::cout << "\n========== 场景 3: >> 与 getline 混用的换行残留 ==========\n";
    {
        fakeInput("25\nAlice\n");        // 先数字,再一行姓名 —— 最常见的数据格式
        int age = 0;
        std::cin >> age;                 // 读走 25,但 '\n' 留在流里!
        char name[32];
        std::cin.getline(name, 32);      // 流里第一个字符就是 '\n' -> 读到空串
        std::cout << "未修复: age = " << age
                  << ", 紧接着的 getline 读到: [" << name << "]  <- 空!\n";
    }
    {
        fakeInput("25\nAlice\n");
        int age = 0;
        std::cin >> age;                 // 读走 25
        std::cin.ignore(1024, '\n');     // 修复: 丢弃最多 1024 个字符直到 '\n'(含)
        char name[32];
        std::cin.getline(name, 32);      // 这次能读到 "Alice"
        std::cout << "修复后:   age = " << age << ", name = [" << name << "]\n";
    }

    std::cout << "\n========== 场景 4: istringstream 结构化读取 ==========\n";
    {
        // CSV 风格一行: "姓名,年龄,成绩"。用 getline 的第三个参数指定分隔符 ','。
        std::istringstream line("John,25,88.5");
        std::string name, field;
        int age = 0;
        double score = 0.0;
        std::getline(line, field, ',');          // 读到第一个 ',' 为止(不消费 ',' 的问题:
                                                 // getline 会消费分隔符,所以下一段从 25 开始)
        name = field;                            // "John"
        std::getline(line, field, ',');          // "25"
        age = std::stoi(field);                  // 字符串 -> int(std::stoi 失败会抛异常)
        std::getline(line, field);               // 最后一段读到行尾: "88.5"
        score = std::stod(field);                // 字符串 -> double
        std::cout << "CSV 解析: 姓名=" << name << " 年龄=" << age << " 成绩=" << score << "\n";
    }
    {
        // 空白分隔的数值,用 >> 解析,并检查流状态(fail bit):
        std::istringstream good("25 88.5");      // 合法输入
        int n = 0;
        double d = 0.0;
        if (good >> n >> d) {                    // 两个提取都成功才为 true
            std::cout << "解析成功: n=" << n << " d=" << d << "\n";
        }
        std::istringstream bad("abc 88.5");      // 第一段不是数字
        if (bad >> n >> d) {                     // 提取 'abc' 为 int 失败 -> failbit
            std::cout << "解析成功\n";
        } else {
            std::cout << "解析失败: 流进入 fail 状态('abc' 无法转成 int)\n";
        }
        // 工程要点: 解析外部数据(配置文件、网络报文)必须检查失败,
        // 不能假设输入格式永远正确 —— 这跟"字符串不越界"是同一类安全意识。
    }

    std::cout << "\n========== 场景 5: std::string 登场(承上启下) ==========\n";
    {
        // 同一个任务 —— "读一整行" —— 用 C 风格与 std::string 各做一遍:
        std::istringstream in("C++ Primer Plus is a great book for beginners!");
        std::string s;
        std::getline(in, s);                     // 自由函数 getline(流, std::string)
        std::cout << "std::string 整行: [" << s << "]\n";
        std::cout << "  长度 = " << s.size() << " 字符(46,不用数,直接给)\n";
        std::string t = s + " (and it never overflows!)";   // 拼接自动扩容
        std::cout << "  拼接后长度 = " << t.size() << "\n";

        std::istringstream in2("C++ Primer Plus is a great book for beginners!");
        char cb[16];                             // 固定 16 字节
        in2.getline(cb, 16);                     // 成员 getline: 最多读 15 个字符
        std::cout << "char[16] 只能装下: [" << cb << "](被截断为 15 字符)\n";
        // 对比结论: 同样一句 46 字符的话,char[16] 只能截断保存(数据丢失),
        // 若用 strcpy 直接拷则是溢出(见 01 例程);std::string 自动增长,全部装下。
    }
    {
        // 数量级对比: std::string 装 1000 万个字符毫无压力(数据在堆上,自动扩容);
        // 而栈上数组有硬上限 —— 本机实测 ulimit -s = 8192 KB(8 MiB),
        // 1000 万字符 = 9.5 MiB 已经超过栈上限,char[10000000] 会直接栈溢出崩溃。
        std::string big(10000000, 'a');          // 1000 万个 'a',约 9.5 MiB
        std::cout << "std::string(10000000, 'a'): size = " << big.size() << " 字节\n";
        std::cout << "  big.front() = '" << big.front() << "', big.back() = '"
                  << big.back() << "'\n";        // 首尾字符验证内容
        // std::string 提供 O(1) 的 size()(内部维护长度成员),
        // 而 strlen 要 O(n) 扫描(见 01 例程)—— 又一个安全之外的效率优势。
    }

    // 承上启下: std::string 是 <string> 中的类,自动管理内存、可拼接、可比较、
    // 永不越界。本文件夹只做"引路",完整讲解在第 16 文件夹 "16-string与STL":
    //   构造/赋值、容量(size/capacity/reserve)、迭代器与算法、
    //   std::string_view、以及它与 STL 容器(如 vector<char>)的关系。
    // 对应《C++ Primer Plus》第 4 章 4.3 节 "String Class" 的过渡叙事:
    // 先彻底理解 C 风格字符串的脆弱,才能体会 std::string 的价值。

    std::cin.rdbuf(savedCin);            // 把 cin 的输入源还给真正的键盘(stdin)
    std::cout << "\n(演示结束,cin 已恢复为真实输入源)\n";
    return 0;                            // 正常退出
}

// ============================================================================
// 运行结果与解析(真实编译运行输出,非手写)
// ============================================================================
// 编译(零警告):
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_字符串输入与安全.cpp -o /tmp/03_字符串输入与安全.bin
// 运行:
//   /tmp/03_字符串输入与安全.bin
//
// [真实输出,原样粘贴自 /tmp/dsh_03_str_03.txt]
//   ========== 场景 1: cin >> 遇空白停止的坑 ==========
//   第 1 次 >>: [Zhang]
//   第 2 次 >>: [San]
//   第 3 次 >>: age = 25
//
//   ========== 场景 2: getline 与 get 的区别 ==========
//   getline 第 1 行: [Hello C++]
//   getline 第 2 行: [World]
//   get 第 1 行:   [Hello C++]
//   get 之后流里第一个字符: '
//   ' (ASCII 10)
//   get 第 2 行:   []  <- 读到空串,经典坑!
//   修复后 get 第 2 行: [World]
//
//   ========== 场景 3: >> 与 getline 混用的换行残留 ==========
//   未修复: age = 25, 紧接着的 getline 读到: []  <- 空!
//   修复后:   age = 25, name = [Alice]
//
//   ========== 场景 4: istringstream 结构化读取 ==========
//   CSV 解析: 姓名=John 年龄=25 成绩=88.5
//   解析成功: n=25 d=88.5
//   解析失败: 流进入 fail 状态('abc' 无法转成 int)
//
//   ========== 场景 5: std::string 登场(承上启下) ==========
//   std::string 整行: [C++ Primer Plus is a great book for beginners!]
//     长度 = 46 字符(46,不用数,直接给)
//     拼接后长度 = 72
//   char[16] 只能装下: [C++ Primer Plus](被截断为 15 字符)
//   std::string(10000000, 'a'): size = 10000000 字节
//     big.front() = 'a', big.back() = 'a'
//
//   (演示结束,cin 已恢复为真实输入源)
//
//
// 输出逐行解析(教学核心):
//   1) 场景 1 三行输出完美演示 ">> 遇空白停止":
//      "Zhang San 25" 三次提取分别得到 Zhang / San / 25 —— 每次 >> 都跳过前导空白、
//      读到下一个空白为止,空白本身留在流里。想读"全名"却只拿到名字的坑由此而来;
//      残留的 " San 25\n" 会继续污染后续读取(这也是为什么混用前要想清楚)。
//   2) 场景 2 第一组: getline 两次依次得到 [Hello C++] 和 [World] —— getline 消费了
//      '\n',所以第二次直接读下一行。第二组: get 第一次读到 [Hello C++],然后
//      peek 显示流里第一个字符是 ASCII 10('\n'),第二次 get 读到空串 [] —— 这就是
//      "get 留下换行符"的铁证,也是书上强调的经典坑;第三组用无参 get() 吃掉 '\n'
//      后,第二次 get 正常读到 [World]。
//   3) 场景 3: 先 >> 读数字 25,'\n' 残留;紧接着 getline 读到空串(未修复);
//      ignore(1024, '\n') 把残留清掉后,getline 正常读到 [Alice]。工程上
//      "数字后跟一行文本"的输入格式极常见(配置文件、命令行应答),这个坑几乎必踩。
//   4) 场景 4: CSV 行 "John,25,88.5" 按 ',' 拆成三段,stoi/stod 转数值,
//      输出 姓名=John 年龄=25 成绩=88.5;空白分隔的 "25 88.5" 用 >> 解析成功,
//      而 "abc 88.5" 使流进入 fail 状态,被 if 分支捕获并打印失败信息 ——
//      解析外部数据必须检查失败,是"输入不可信"安全意识的起点。
//   5) 场景 5 是承上启下的关键对比:
//      同一句 46 字符的话 —— std::string 整行装下(size() 直接报 46,不用数),
//      拼接后 72;char[16] 只能截断成前 15 字符 "C++ Primer Plus"(getline 的
//      n-1 规则: 最多读 15 个,留 1 格给 '\0')。数字对比一目了然:
//      固定缓冲区 = 截断或溢出二选一;std::string = 自动扩容,全装下。
//      1000 万个字符(约 9.5 MiB)对 std::string 毫无压力(size = 10000000),
//      而栈上数组受默认 8 MiB 栈上限(本机实测 ulimit -s = 8192 KB)约束,
//      char[10000000] 会直接栈溢出。另外 size() 是 O(1)(类内部维护长度),
//      strlen 要 O(n) 扫描 —— 安全之外,std::string 还更快。
// ============================================================================
