/*
 * ============================================================
 * 02_文件流.cpp —— ifstream/ofstream 读写文本文件
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 17 章《输入、输出和文件》——
 *             文件输入/输出（ifstream / ofstream / fstream）
 * 学习目标：
 *   1. 打开文件、写文本、逐行 getline 读回、追加模式（ios::app）
 *   2. 用 is_open() 检查打开失败（文件不存在、目录不存在），杜绝静默失败
 *   3. 理解相对路径的解析基准 = 当前工作目录（cwd），以及工程中的真实事故
 *   4. 对比 getline（按行）与 >>（按空白）两种读取方式
 *   5. 认识 Linux 换行符 LF 与 Windows CRLF 的跨平台差异（真实数据）
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 02_文件流.cpp -o /tmp/02_文件流.bin
 *   /tmp/02_文件流.bin
 *   演示文件全部创建在 /tmp/17-io-demo/ 下（程序结束后保留，可 cat 查看）
 * ============================================================
 */
#include <iostream>   // cout / cerr
#include <fstream>    // ifstream / ofstream：文件输入输出流
#include <string>     // std::string / std::getline
#include <filesystem> // current_path / create_directories / file_size：操作路径与文件系统

int main() {
    // ---------- 1. 当前工作目录：相对路径的"基准点" ----------
    // 真实场景：程序里写 "data.txt" 时，实际打开的是 <cwd>/data.txt。
    // cwd 由启动方式决定：终端里手动运行=终端目录；cron 任务=home 目录；
    // systemd 服务=可配置的 WorkingDirectory。这就是"换了个地方启动程序，
    // 文件就找不到了"的原因。
    std::cout << "当前工作目录（cwd）= " << std::filesystem::current_path() << "\n";

    // 演示目录固定用绝对路径 /tmp/17-io-demo，与 cwd 无关（工程上推荐的做法：
    // 关键文件用绝对路径或先显式设置 cwd，见第 7 步）
    const std::string dir = "/tmp/17-io-demo";
    std::filesystem::create_directories(dir);  // 目录不存在则创建（多级一并创建）

    // ---------- 2. 写文件（默认模式 = ios::out | ios::trunc：覆盖式）----------
    // 真实场景：导出报表、写配置文件、生成测试数据。
    const std::string scoreFile = dir + "/成绩.txt";
    {
        std::ofstream out(scoreFile);          // 构造时打开；文件已存在则直接清空重写
        if (!out.is_open()) {                  // 打开失败必须检查（写不进去时 out 是"假成功"）
            std::cerr << "打开 " << scoreFile << " 失败！\n";
            return 1;
        }
        out << "张三 90\n";                    // 三行"姓名 分数"，真实小数据
        out << "李四 85.5\n";
        out << "王五 97\n";
        // 注意：此刻查 file_size 会得到 0！3 行共 32 字节还在 ofstream 的缓冲区里
        // （约 8KB），没交给操作系统——与 01 演示 5 同理。离开作用域析构时才落盘。
        std::cout << "已写入 " << scoreFile << "（3 行，此刻 file_size="
                  << std::filesystem::file_size(scoreFile) << " 字节，数据还在缓冲区）\n";
    }                                          // 离开作用域自动 close（析构时 flush 落盘）

    // ---------- 3. 逐行读回：while (getline(...)) 是标准姿势 ----------
    // 真实场景：读配置文件、读日志、按行处理数据。
    {
        std::ifstream in(scoreFile);           // 默认模式 ios::in（只读）
        if (!in.is_open()) {                   // 文件不存在时这里就是 false
            std::cerr << "打开 " << scoreFile << " 失败！\n";
            return 1;
        }
        std::string line;                      // getline 的目标：每行内容（不含 '\n'）
        int n = 0;
        // getline 返回流对象本身，可转 bool（= !fail()）：读到 EOF 时置位并结束循环
        while (std::getline(in, line)) {
            std::cout << "第 " << ++n << " 行：[" << line << "]\n";  // 括号便于看清行边界
        }
        std::cout << "getline 共读出 " << n << " 行（行尾不含换行符）\n\n";
    }

    // ---------- 4. 追加模式：ios::app ----------
    // 真实场景：日志追加写、账单流水不断累加——绝不能覆盖历史数据！
    {
        std::ofstream out(scoreFile, std::ios::app);   // app = append：从文件末尾接着写
        if (!out.is_open()) { return 1; }
        out << "赵六 78\n";                            // 追加第 4 行
        // 此刻 file_size=32：第一段 3 行 32 字节已在上一块析构时落盘；
        // 本段"赵六 78\n" 10 字节还在本块缓冲区里，等本块结束析构后才到 42 字节。
        std::cout << "追加 1 行后 file_size = "
                  << std::filesystem::file_size(scoreFile)
                  << " 字节（追加内容还在缓冲区，块结束析构后变 42）\n\n";
    }

    // ---------- 5. 打开失败检查：is_open() ----------
    // 真实场景：配置路径写错、磁盘未挂载、权限不足——不检查就是静默的"文件全空"。
    {
        std::ifstream bad("/tmp/17-io-demo/不存在的文件.txt");
        std::cout << "读不存在的文件：is_open() = " << bad.is_open()
                  << "  → 必须检查后报错，绝不能继续往下读\n";
    }
    {
        std::ofstream bad2("/tmp/17-io-demo/不存在的目录/x.txt");  // 父目录不存在
        std::cout << "写不存在的目录：is_open() = " << bad2.is_open()
                  << "  → 打开也会失败（目录要先 create_directories）\n\n";
    }

    // ---------- 6. getline 与 >> 的对比 ----------
    // 真实场景：一行里既有名字又有分数，怎么拆？getline 按行、>> 按空白。
    {
        std::ifstream in(scoreFile);
        std::string name;
        double score = 0;
        double sum = 0;
        int count = 0;
        // >> 自动跳过换行符/空格：每次循环读一个"姓名"一个"分数"
        // （分数是 double，"90" 会先按整数解析再转成 90.0）
        while (in >> name >> score) {
            sum += score;
            ++count;
            std::cout << ">> 解析：姓名=" << name << "  分数=" << score << "\n";
        }
        std::cout << "共 " << count << " 人，平均分 = " << sum / count << "\n\n";
        // 对比：getline 拿到的是"整行含空格"，适合保留行结构；
        //        >> 拿到的是"按空白切的字段"，适合结构化解析。
    }

    // ---------- 7. 相对路径与 cwd：演示"换目录启动"的坑 ----------
    // 真实事故：某服务由 cron 在 03:00 启动，代码写的是相对路径 "report.txt"，
    // 开发时手动运行在项目目录一切正常，cron 启动后 cwd 变成 home，
    // report.txt 被写到 home 下，程序找不到自己刚写的文件。
    {
        std::filesystem::current_path(dir);            // 模拟"程序从别处启动"：切到演示目录
        std::cout << "已切换到 cwd = " << std::filesystem::current_path() << "\n";
        std::ofstream rel("相对路径.txt");             // 相对路径：实际落在 <cwd>/相对路径.txt
        if (rel.is_open()) {
            rel << "我是相对路径创建的\n";
            std::cout << "相对路径文件落在 " << (dir + "/相对路径.txt") << "\n";
        }
        // 又是缓冲区现象：rel 还没析构，所以此刻 file_size=0；ls -l 才见真实 28 字节
        std::cout << "验证：该文件真实存在，此刻 file_size = "
                  << std::filesystem::file_size(dir + "/相对路径.txt")
                  << " 字节（数据还在缓冲区，析构后才 28）\n\n";
    }

    // ---------- 8. 收尾：把演示文件完整读出来展示 ----------
    // 真实场景：程序处理完数据，最后一步往往要"回读自检"。
    {
        std::ifstream in(scoreFile);
        std::string line;
        std::cout << "最终 " << scoreFile << " 全部内容（此时所有 ofstream 已析构落盘）：\n";
        while (std::getline(in, line)) {
            std::cout << "  " << line << "\n";
        }
        // 所有写入流都已销毁，磁盘上的真实大小 = 42 字节（4 行，见下方 ls -l 核对）
        std::cout << "文件最终大小 = " << std::filesystem::file_size(scoreFile) << " 字节\n";
    }
    std::cout << "\n演示文件保留在 /tmp/17-io-demo/ 下（成绩.txt、相对路径.txt），"
                 "可用 cat / od 命令查看真实字节内容。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译：g++ -std=c++17 -Wall -Wextra -pedantic 02_文件流.cpp -o /tmp/02_文件流.bin
   零警告通过。运行：/tmp/02_文件流.bin

   程序输出（原样粘贴，本机实测 g++ 15.2 / Ubuntu 26.04 / x86-64）：
   当前工作目录（cwd）= "/home/a/dev/17-输入输出与文件"
   已写入 /tmp/17-io-demo/成绩.txt（3 行，此刻 file_size=0 字节，数据还在缓冲区）
   第 1 行：[张三 90]
   第 2 行：[李四 85.5]
   第 3 行：[王五 97]
   getline 共读出 3 行（行尾不含换行符）

   追加 1 行后 file_size = 32 字节（追加内容还在缓冲区，块结束析构后变 42）

   读不存在的文件：is_open() = 0  → 必须检查后报错，绝不能继续往下读
   写不存在的目录：is_open() = 0  → 打开也会失败（目录要先 create_directories）

   >> 解析：姓名=张三  分数=90
   >> 解析：姓名=李四  分数=85.5
   >> 解析：姓名=王五  分数=97
   >> 解析：姓名=赵六  分数=78
   共 4 人，平均分 = 87.625

   已切换到 cwd = "/tmp/17-io-demo"
   相对路径文件落在 /tmp/17-io-demo/相对路径.txt
   验证：该文件真实存在，此刻 file_size = 0 字节（数据还在缓冲区，析构后才 28）

   最终 /tmp/17-io-demo/成绩.txt 全部内容（此时所有 ofstream 已析构落盘）：
     张三 90
     李四 85.5
     王五 97
     赵六 78
   文件最终大小 = 42 字节

   演示文件保留在 /tmp/17-io-demo/ 下（成绩.txt、相对路径.txt），可用 cat / od 命令查看真实字节内容。

   【配套 shell 实测：查看文件真实字节（bash 命令，输出原样粘贴）】
   $ ls -l /tmp/17-io-demo/
   total 8
   -rw-rw-r-- 1 a a 42 Aug 18 21:06 成绩.txt
   -rw-rw-r-- 1 a a 28 Aug 18 21:06 相对路径.txt
   $ cat /tmp/17-io-demo/成绩.txt
   张三 90
   李四 85.5
   王五 97
   赵六 78
   $ od -c /tmp/17-io-demo/成绩.txt
   0000000 345 274 240 344 270 211       9   0  \n 346 235 216 345 233 233
   0000020       8   5   .   5  \n 347 216 213 344 272 224       9   7  \n
   0000040 350 265 265 345 205 255       7   8  \n
   0000052
   （相对路径.txt 的 od -c：9 个汉字 ×3 字节 + '\n'，结束偏移 0000034 八进制 = 28 十进制）

   逐行解析（结合知识点）：
   - "当前工作目录（cwd）= \"/home/a/dev/17-输入输出与文件\""：程序从该目录启动，
     相对路径就以它为基准（注意 std::filesystem::path 的 << 输出自带引号）。
     cwd 由启动方式决定：手动运行=终端目录、cron 任务=home 目录、
     systemd 服务=WorkingDirectory 配置——同一份代码，启动方式不同行为就不同。
   - "已写入 ...（3 行，此刻 file_size=0 字节，数据还在缓冲区）"：写入完成但
     文件大小是 0！3 行共 32 字节还躺在 ofstream 的缓冲区里（约 8KB），没有交给
     操作系统——与 01 演示 5 完全相同的缓冲现象，只是这里"踩坑"的是自己：
     写完立刻查文件大小、或立刻让另一个进程读，都会看到空文件/空内容。
     块结束析构时才真正落盘（后面 ls -l 的 42 字节就是全部落盘后的结果）。
   - "第 1 行：[张三 90]"：getline 按 '\n' 切行、剥掉行尾换行，中括号里就是
     一行完整内容，中间的空格被保留——这是 >> 做不到的（>> 会按空白再切一刀）。
     "getline 共读出 3 行"：while (getline(in, line)) 是读文本文件的标准循环，
     读到 EOF 自动结束，不多读不少读（对比 03 演示 2 里 eof() 陷阱循环）。
   - "追加 1 行后 file_size = 32"：第一段 3 行 32 字节已在上一块析构时落盘；
     本段"赵六 78\n"（10 字节）还在本块缓冲区，所以此刻是 32 而不是 42。
     ios::app 从文件尾接着写，历史 3 行完好；若误用默认 trunc 模式，历史会被清空
     （真实事故：日志被覆盖）。最终 ls -l 42 字节 = 追加 10 字节后全部落盘。
   - "读不存在的文件：is_open() = 0" 与 "写不存在的目录：is_open() = 0"：
     打开失败时流对象仍然"存在"，只是 is_open()=false、fail()=true。
     不检查就 getline/写入，结果是"一行都读不到/什么都没写进去"且毫无报错——
     必须每次打开后检查 is_open()，这是文件编程第一铁律。
   - ">> 解析：姓名=张三 分数=90"×4：>> 自动跳过包括换行在内的所有空白，
     把 4 行切成 8 个 token 两两配对；平均分 87.625 = (90+85.5+97+78)/4，
     分数按 double 读入（"90" 解析为 90.0）。真实场景：从报表/日志文件
     提取数值字段做统计。
   - "已切换到 cwd = /tmp/17-io-demo" + "相对路径文件落在 ..."：同一份代码，
     cwd 不同 → 相对路径落点就不同。真实事故：cron 凌晨启动的脚本用相对路径
     写 report.txt，结果写进了 home 目录，业务系统第二天找不到文件。
     对策：关键文件用绝对路径，或程序开头显式 current_path() 固定 cwd。
   - "验证：... 此刻 file_size = 0（析构后才 28）"：第三次见到缓冲现象——
     rel 流还没析构。ls -l 显示磁盘真实 28 字节："我是相对路径创建的\n" =
     9 个汉字 × 3 字节 + '\n' = 28；od -c 结束偏移 0000034 八进制 = 28 十进制，
     与 ls -l 完全一致。
   - 文件大小账（od -c 逐字节核对）：UTF-8 汉字每字 3 字节，ASCII 字符 1 字节。
     "张三 90\n" = 6+1+2+1 = 10 字节；"李四 85.5\n" = 6+1+4+1 = 12；
     "王五 97\n" = 10；"赵六 78\n" = 10。3 行 32、4 行 42——正好解释程序里
     0 → 32 → 42 三个数字：缓冲中、第一段落盘、全部落盘。
   - 换行符事实（od -c 里每个行尾的 \n）：Linux/Unix 文本文件每行以单个
     LF（'\n'，0x0A）结尾；Windows 文本模式写入时自动把 '\n' 转成
     CRLF（'\r''\n' 两个字节）。同一文件 Linux 写、Windows 读，行尾会多出
     '\r'——跨平台文本文件混用的经典坑（git 的 core.autocrlf 就是为协调它）。
   - 演示文件保留在 /tmp/17-io-demo/ 下：文件是程序之外的"真实产物"，
     讲解时直接 cat / od / ls -l 展示程序写出来的字节，这就是工程里
     "程序跑完看产物"的日常。 */