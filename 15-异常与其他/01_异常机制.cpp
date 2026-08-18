// ============================================================================
// 01_异常机制.cpp —— try/catch/throw 基本流程、栈展开、类型匹配、自定义异常
// 对应知识点：《C++ Primer Plus（第6版）》第15章「友元、异常和其他」之异常部分
// 学习目标：
//   1. 掌握 try/catch/throw 三段式基本流程（抛出点 → 栈展开 → 捕获点）；
//   2. 通过打印日志亲眼观察"栈展开"：异常抛出后，沿途局部对象自动析构；
//   3. 掌握异常类型"按精确匹配"的规则：派生类 handler 必须写在基类前面；
//   4. 学会用 catch(...) 兜底、用继承 std::exception 自定义异常类；
//   5. 了解"错误码 vs 异常"的真实行业之争（Google/Chromium 禁用 vs LLVM 使用）。
// 编译运行（必须零警告通过）：
//   g++ -std=c++17 -Wall -Wextra -pedantic 01_异常机制.cpp -o /tmp/01_异常机制.bin
//   /tmp/01_异常机制.bin
// ============================================================================
#include <exception>   // std::exception：所有标准异常的基类（自定义异常要继承它）
#include <fstream>     // std::ifstream：文件输入流，用来演示"打开文件失败"
#include <iostream>    // std::cout / std::endl：控制台输出
#include <stdexcept>   // std::runtime_error / std::out_of_range：标准异常类
#include <string>      // std::string：异常信息与探针名字的载体
#include <vector>      // std::vector：演示容器越界（at() 抛 out_of_range）

// ---------------------------------------------------------------------------
// 第 1 部分：try/catch/throw 基本流程 + 观察栈展开（stack unwinding）
// ---------------------------------------------------------------------------

// "观察探针"类：构造、析构都打印日志，用来证明异常传播路径上的局部对象
// 在栈展开时被自动析构 —— 这正是 RAII 能保证资源释放的底层机制
class UnwindProbe {
public:
    // 构造时记录名字并打印"诞生"日志
    explicit UnwindProbe(const std::string& name) : name_(name) {
        std::cout << "  [构造] " << name_ << " 诞生\n";
    }
    // 析构时打印"销毁"日志：栈展开时编译器会为它生成自动调用
    ~UnwindProbe() {
        std::cout << "  [析构] " << name_ << " 销毁（栈展开自动调用）\n";
    }
private:
    std::string name_;  // 探针的名字，仅用于打印日志
};

// 最内层函数：创建局部对象后抛出异常 —— 这里是"抛出点"
void deep() {
    UnwindProbe probe("deep() 的局部对象");   // 本函数帧内的局部对象 A
    std::cout << "  deep() 准备抛出 std::runtime_error...\n";
    throw std::runtime_error("deep() 抛出的异常");  // 抛出点：控制流从这里中断
}

// 中间层函数：不捕获异常，让它继续向上传播；但本帧的局部对象必须析构
void middle() {
    UnwindProbe probe("middle() 的局部对象");  // 本函数帧内的局部对象 B
    deep();  // 异常从这里"穿过"middle() 继续向上抛
    // 下面这行永远执行不到：异常一旦抛出，其后的语句全部跳过
    std::cout << "  middle() 异常后的语句（永远不会执行）\n";
}

// 真实场景：读取文件。注意 std::ifstream 打开失败时【不会抛异常】，
// 只把流的 failbit 置位 —— 所以必须先手动检查再 throw，
// 这正是"库不抛、由我们决定何时把它转成异常"的典型写法
void readFile(const std::string& path) {
    std::ifstream in(path);        // 构造流对象并尝试打开文件
    if (!in) {                     // 等价于 in.fail()：打开失败
        throw std::runtime_error("无法打开文件: " + path);  // 手动转成异常
    }
    std::string line;              // 存放第一行内容
    std::getline(in, line);        // 读第一行（本例文件不存在，执行不到这里）
    std::cout << "  文件第一行: " << line << "\n";
}

// ---------------------------------------------------------------------------
// 第 3 部分：自定义异常类（行业标准做法：继承 std::exception 并重写 what()）
// ---------------------------------------------------------------------------

// 自定义"除零错误"异常：继承 std::exception，让所有 catch(std::exception&)
// 的代码（包括库代码）都能统一接住它 —— 这是多态在异常体系中的应用
class DivideByZeroError : public std::exception {
public:
    // 构造时把错误细节存下来，what() 时返回
    explicit DivideByZeroError(const std::string& detail) : detail_(detail) {}
    // what() 必须声明为 noexcept：C++11 起基类的 what() 就是 noexcept，
    // 重写时保持一致（异常信息本身不能抛异常，否则会 terminate）
    const char* what() const noexcept override {
        return detail_.c_str();  // std::string 转 C 风格字符串（与基类签名匹配）
    }
private:
    std::string detail_;  // 错误描述，如"除数为 0：10 / 0"
};

// 真实场景：除法计算器。注意：整数除零在 C++ 里是"未定义行为"，
// 不会自动抛异常（浮点除零才可能得到 inf），所以必须手动检查再 throw
double safeDivide(double a, double b) {
    if (b == 0.0) {  // 手动检查除数
        throw DivideByZeroError("除数为 0：" + std::to_string(a) + " / 0");
    }
    return a / b;  // 除数非 0，正常计算
}

// 根据参数抛出不同类型，用来演示"按类型精确匹配"（不匹配就找下一个 handler）
void throwByCode(int code) {
    if (code == 1) throw 42;              // 抛 int
    if (code == 2) throw std::string("一个 string 异常");  // 抛 std::string
    throw 3.14;                           // 抛 double（作为兜底）
}

// ---------------------------------------------------------------------------
// 主函数：按演示顺序组织
// ---------------------------------------------------------------------------
int main() {
    // ---------- 演示 1：基本流程 + 栈展开 ----------
    std::cout << "========== 演示 1：try/catch/throw 与栈展开 ==========\n";
    std::cout << "main() 进入 try 块\n";
    try {
        UnwindProbe probe("main() try 块内的局部对象");  // 本帧局部对象 C
        middle();  // 调用链 main → middle → deep，异常沿此链反向传播
        // 下面这行不会执行：middle() 抛出的异常先于它到达
        std::cout << "  try 块末尾的语句（永远不会执行）\n";
    } catch (const std::runtime_error& e) {
        // 捕获点：按引用捕获（const &），避免异常对象被再次拷贝
        std::cout << "  [捕获] " << e.what() << "\n";
    }
    std::cout << "  异常已被捕获，main() 继续执行（异常被处理 = 程序不终止）\n\n";

    // ---------- 演示 2：类型精确匹配 + catch(...) ----------
    std::cout << "========== 演示 2：异常类型匹配规则 ==========\n";
    try {
        throwByCode(1);  // 抛 int
    } catch (double e) {  // 故意把 double 放前面：int 不会隐式转 double 来匹配
        std::cout << "  catch(double) 接住（不会执行）\n";
    } catch (int e) {  // 精确匹配 int
        std::cout << "  抛 int → 跳过 double handler，精确命中 catch(int)：" << e << "\n";
    }
    try {
        throw std::out_of_range("vector 下标越界");  // 派生类异常
    } catch (const std::out_of_range& e) {  // 派生类 handler 在前：精确匹配优先
        std::cout << "  派生类 handler 在前 → 精确匹配：" << e.what() << "\n";
    } catch (const std::logic_error& e) {  // 基类 handler 在后兜底
        std::cout << "  基类 handler 在后（若调到前面会「截胡」派生类）\n";
    }
    try {
        throwByCode(2);  // 抛 std::string，没有任何匹配的 handler
    } catch (int e) {           // int handler：不匹配
        std::cout << "  catch(int)（不匹配）\n";
    } catch (const char* e) {   // const char* handler：不匹配（string ≠ const char*）
        std::cout << "  catch(const char*)（不匹配）\n";
    } catch (...) {  // 兜底捕获所有：任何类型、任何对象都能接住
        std::cout << "  没有任何精确匹配 → catch(...) 兜底接住 std::string\n";
    }
    std::cout << "\n";

    // ---------- 演示 3：自定义异常类 ----------
    std::cout << "========== 演示 3：自定义异常类 ==========\n";
    try {
        double r = safeDivide(10.0, 0.0);  // 除数为 0 → 抛 DivideByZeroError
        std::cout << "  safeDivide 结果：" << r << "\n";  // 不会执行
    } catch (const DivideByZeroError& e) {  // 捕获自定义异常
        std::cout << "  [捕获自定义异常] " << e.what() << "\n";
    }
    std::cout << "\n";

    // ---------- 演示 4：真实场景 ----------
    std::cout << "========== 演示 4：真实场景（文件失败 / 容器越界）==========\n";
    try {
        // 场景 A：打开不存在的文件 —— ifstream 不抛，手动检查后 throw
        readFile("/tmp/不存在的文件_教学演示.txt");
    } catch (const std::runtime_error& e) {
        std::cout << "  [捕获] " << e.what() << "\n";
    }
    try {
        // 场景 B：vector 越界 —— operator[] 不检查边界（和裸数组一样快但危险），
        // at() 才做边界检查，越界抛 std::out_of_range
        std::vector<int> v{10, 20, 30};  // 只有 3 个元素，合法下标 0..2
        int x = v.at(5);  // 下标 5 越界 → 在赋值前就先抛异常
        std::cout << "  v.at(5) = " << x << "\n";  // 不会执行
    } catch (const std::out_of_range& e) {
        std::cout << "  [捕获 std::out_of_range] " << e.what() << "\n";
    }
    std::cout << "\n";

    // ---------- 演示 5（说明，无代码）：错误码 vs 异常的真实行业之争 ----------
    // Google C++ 风格指南原文："We do not use C++ exceptions."（我们不用 C++ 异常），
    //   Chromium 同样禁用，编译时加 -fno-exceptions。理由：异常破坏"只为使用付费"
    //   原则（开启异常会让每个二进制都带上异常表，增大体积/地址空间压力）；
    //   异常安全代码难写难审；控制流不直观；与大量 C 代码/回调边界不友好。
    // LLVM/Clang 则默认开启异常支持（LLVM_ENABLE_EXCEPTIONS 默认 ON），因为其标准
    //   库 libc++ 会抛异常；但 LLVM 自身错误处理主要用 llvm::Error/Expected<T>
    //   错误码风格（性能与跨 C API 边界考虑），2018 年社区还专门讨论过是否彻底
    //   禁用异常。详见本文件夹 README.md 第 5 节，这里只给结论：没有绝对正确，
    //   取决于项目的历史包袱、性能约束与团队规范。
    std::cout << "========== 演示 5：错误码 vs 异常（行业之争）==========\n";
    std::cout << "  Google/Chromium：禁用异常（-fno-exceptions，用错误码/Status）\n";
    std::cout << "  LLVM：默认开启异常支持，但错误处理主体用 Expected<T>（错误码风格）\n";
    std::cout << "  详见 README.md 第 5 节的完整对比与理由。\n";

    return 0;  // 所有异常都被捕获，正常退出
}

// ============================================================================
// 运行结果与解析（真实编译运行输出，非手写）
// 编译：g++ -std=c++17 -Wall -Wextra -pedantic 01_异常机制.cpp -o /tmp/01_异常机制.bin
// 运行：/tmp/01_异常机制.bin     （退出码 0，所有异常均被捕获）
// ============================================================================
// ========== 演示 1：try/catch/throw 与栈展开 ==========
// main() 进入 try 块
//   [构造] main() try 块内的局部对象 诞生
//   [构造] middle() 的局部对象 诞生
//   [构造] deep() 的局部对象 诞生
//   deep() 准备抛出 std::runtime_error...
//   [析构] deep() 的局部对象 销毁（栈展开自动调用）
//   [析构] middle() 的局部对象 销毁（栈展开自动调用）
//   [析构] main() try 块内的局部对象 销毁（栈展开自动调用）
//   [捕获] deep() 抛出的异常
//   异常已被捕获，main() 继续执行（异常被处理 = 程序不终止）
//
// 逐行解析：
//   * 三个 [构造] 依次出现：main → middle → deep，局部对象按"调用顺序"入栈创建，
//     与函数调用栈的压栈顺序完全一致。
//   * deep() 打印"准备抛出"后立即 throw，这就是抛出点 —— 抛出后 deep() 里
//     throw 之后的代码不再执行。
//   * 最关键的观察：三个 [析构] 全部出现在 [捕获] 之前，且顺序与构造完全相反
//     （deep → middle → main，后创建的先销毁）。这就是"栈展开"（stack unwinding）：
//     异常沿调用链从深到浅反向传播，编译器逐帧调用沿途局部对象的析构函数，
//     把栈"卷回"到 catch 所在帧。析构顺序 = 栈的 LIFO 特性，不是偶然。
//   * "middle() 异常后的语句"与"try 块末尾的语句"都没打印 —— 异常一旦抛出，
//     其后的语句全部跳过，直到被某个 catch 接住。
//   * [捕获] 之后 main() 继续执行到程序结束 —— 异常被处理 = 程序不终止；
//     若没有任何 catch 接住，std::terminate() 会直接终止进程。
//   * 教学意义：栈展开保证了"沿途局部对象必然析构"——这正是 RAII（见
//     02 例程）能在异常发生时自动释放文件/内存/锁的根本机制。
//
// ========== 演示 2：异常类型匹配规则 ==========
//   抛 int → 跳过 double handler，精确命中 catch(int)：42
//   派生类 handler 在前 → 精确匹配：vector 下标越界
//   没有任何精确匹配 → catch(...) 兜底接住 std::string
//
// 逐行解析：
//   * 第一行：抛出的是 int 42，第一个 handler 是 catch(double)。异常匹配
//     要求"类型精确匹配"，不允许 int→double 的算术转换（这跟函数重载的
//     隐式转换规则不同），所以跳过 double handler，命中第二个 catch(int)。
//   * 第二行：std::out_of_range 是 std::logic_error 的派生类。异常匹配
//     允许"派生类对象匹配基类 handler"（类似引用切片，但安全），因此若
//     logic_error handler 写在前面，out_of_range 会被它"截胡"。行业规则：
//     派生类的 catch 必须写在基类前面 —— 本例正确顺序验证了精确匹配优先。
//   * 第三行：std::string 与 int、const char* 都不同（string ≠ const char*，
//     匹配不允许用户自定义转换），没有任何精确匹配 → 落到最后的 catch(...)。
//     catch(...) 不知道具体类型，只能"接住"；若需要继续向上报告，
//     必须在 catch(...) 里用 throw; 重新抛出原异常（见 README 4.5 节）。
//
// ========== 演示 3：自定义异常类 ==========
//   [捕获自定义异常] 除数为 0：10.000000 / 0
//
// 逐行解析：
//   * 除数为 0 时 safeDivide 手动检查并抛出自定义的 DivideByZeroError。
//     注意：整数除零在 C++ 里是未定义行为、不会自动抛异常；浮点除零在
//     IEEE-754 下只是得到 inf/nan，也不抛 —— 所以"除零异常"必须自己检查
//     自己抛，这是新手最容易误解的点。
//   * 10.000000 是 std::to_string(10.0) 的默认格式（6 位小数），真实输出。
//   * DivideByZeroError 继承 std::exception 并重写 what()：所有按基类
//     捕获的代码（包括库代码）都能统一接住它 —— 多态在异常体系中的应用。
//
// ========== 演示 4：真实场景（文件失败 / 容器越界）==========
//   [捕获] 无法打开文件: /tmp/不存在的文件_教学演示.txt
//   [捕获 std::out_of_range] vector::_M_range_check: __n (which is 5) >= this->size() (which is 3)
//
// 逐行解析：
//   * 第一行：std::ifstream 打开失败【不会抛异常】，只置位 failbit；
//     readFile 里手动检查 !in 后 throw std::runtime_error —— 这是"库不抛、
//     由应用决定何时转成异常"的典型写法（C 库错误码 → C++ 异常的桥接）。
//   * 第二行是 libstdc++ 的 what() 原文：下标 5 >= 容器大小 3 → 越界。
//     vector::at() 做边界检查并抛 std::out_of_range；而 operator[] 与裸数组
//     一样不检查（性能考量），越界是未定义行为 —— 行业实践：下标可能越界时
//     用 at() 或先判断 size()。
//
// ========== 演示 5：错误码 vs 异常（行业之争）==========
//   Google/Chromium：禁用异常（-fno-exceptions，用错误码/Status）
//   LLVM：默认开启异常支持，但错误处理主体用 Expected<T>（错误码风格）
//   详见 README.md 第 5 节的完整对比与理由。
//
// 说明：本演示只输出结论性文字，完整的双方理由（Google 风格指南原文、
// Chromium 编译期禁用、LLVM 的 Expected<T> 与 2018 年讨论）见 README 第 5 节。
// ============================================================================
