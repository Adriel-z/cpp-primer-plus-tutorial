// ============================================================================
// 文件名 : 03_函数重载与模板.cpp
// 知识点 : 《C++ Primer Plus（第6版）》第 8 章「函数探幽」
//          —— 函数重载（overload）与函数模板（template）
// 学习目标 :
//   1. 重载规则：参数列表必须不同，返回类型【不算】重载依据
//   2. 重载决议的匹配等级：精确匹配 > 类型提升 > 类型转换（标准规定）
//   3. 函数模板的基本写法与模板实参推导（T 由实参自动推断）
//   4. 模板与重载共存时的解析规则（同等级非模板优先，精确匹配模板胜出）
//   5. 显式实例化：强制编译器在编译期生成指定类型的代码
// 编译运行 :
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_函数重载与模板.cpp -o /tmp/03_函数重载与模板.bin
//   /tmp/03_函数重载与模板.bin
// ============================================================================

#include <iostream> // std::cout

// ---------------------------------------------------------------------------
// ① 重载演示：同名函数、不同参数列表
// ---------------------------------------------------------------------------
// show(int) 与 show(double)：参数类型不同 → 合法重载。
// 注意两个函数返回类型相同（void）；如果只有返回类型不同，是编译错误
// （见文末【证据 B】：error: ambiguating new declaration）
void show(int x) {
    std::cout << "show(int)    收到 " << x << "\n";
}
void show(double x) {
    std::cout << "show(double) 收到 " << x << "\n";
}

// rank2 同时提供 int/double 两个版本：用来演示匹配等级如何"择优"
void rank2(int x) {
    std::cout << "rank2(int)    收到 " << x << "\n";
}
void rank2(double x) {
    std::cout << "rank2(double) 收到 " << x << "\n";
}

// ---------------------------------------------------------------------------
// ② 函数模板 tMax：一份代码，编译器按需生成任意类型的版本
// ---------------------------------------------------------------------------
// template <typename T> 是模板头：T 是"类型占位符"，由调用实参推导。
// 模板【定义】必须对每个调用点可见（实例化需要完整定义）——
// 所以工程上模板写在头文件里，而不是 .cpp（ODR 规则）
template <typename T>
T tMax(T a, T b) {
    // __PRETTY_FUNCTION__ 是 GCC 内置宏：打印当前函数的完整签名，
    // 模板里会显示 [with T = 具体类型]，用来"看见"实例化结果
    std::cout << "模板实例 [" << __PRETTY_FUNCTION__ << "] 返回 ";
    return a > b ? a : b;  // 模板要求 T 支持 > 运算符 —— 隐式约束
}

// ---------------------------------------------------------------------------
// ③ 与模板同名的普通函数 myMax(int,int)：演示"模板与重载共存时的解析"
// ---------------------------------------------------------------------------
// 模板 myMax 与普通函数 myMax 构成"重载集合"：调用时编译器要在两者之间决议
template <typename T>
T myMax(T a, T b) {
    std::cout << "模板实例  [" << __PRETTY_FUNCTION__ << "] 返回 ";
    return a > b ? a : b;
}
// 普通函数 myMax(int,int)：只接受 int。
// 注意它出现在模板之后 —— C++ 允许，重载决议看的是"最终的重载集合"
int myMax(int a, int b) {
    std::cout << "普通函数  [" << __PRETTY_FUNCTION__ << "] 返回 ";
    return a > b ? a : b;
}

// ---------------------------------------------------------------------------
// ④ 显式实例化：强制编译器生成 long 版本的代码
// ---------------------------------------------------------------------------
// 语法：template + 具体类型 + 函数签名（无函数体）。
// 即使程序从不调用 myMax(long,long)，下面这行也会让编译器
// 在编译期生成一份 long 版本的实体代码 —— nm 符号表可见（文末证据）
template long myMax(long, long);

// 主函数
int main() {
    // ========== 1. 重载规则：参数列表必须不同，返回类型不算 ==========
    std::cout << "========== 1. 重载：参数列表必须不同 ==========\n";
    show(5);       // int 实参 → 精确匹配 show(int)
    show(5.5);     // double 实参 → 精确匹配 show(double)
    // show(5) 与 show(5.5) 是两个不同的函数，靠【实参类型】在编译期分流 ——
    // 这就是重载的意义：同一个名字表达"对不同类型的同一操作"
    std::cout << "注：仅返回类型不同的两个函数无法重载（文末【证据 B】实测报错）\n";

    // ========== 2. 重载决议的匹配等级：精确 > 提升 > 转换 ==========
    std::cout << "\n========== 2. 匹配等级（精确 / 提升 / 转换） ==========\n";
    rank2(5);      // 精确匹配 rank2(int)：int → int，零转换
    rank2(5.5);    // 精确匹配 rank2(double)：double → double
    rank2('a');    // 'a' 是 char：char→int 是【提升】(97)，char→double 是【转换】
                   // 提升等级高于转换 → 选中 rank2(int)，实参变成 97
    // 上面三行说明：重载决议不是"猜"，而是按标准规定的等级排序择优
    std::cout << "（匹配等级标准：精确匹配 > 提升 > 转换，见 [over.match.best]）\n";

    // ========== 3. 函数模板：T 由实参推导 ==========
    std::cout << "\n========== 3. 模板实参推导 ==========\n";
    std::cout << "tMax(3, 5)   → ";  // 两个 int → T 推导为 int
    std::cout << tMax(3, 5) << "\n";
    std::cout << "tMax(2.5,1.8)→ ";  // 两个 double → T 推导为 double
    std::cout << tMax(2.5, 1.8) << "\n";
    std::cout << "tMax('a','z')→ ";  // 两个 char → T 推导为 char
    std::cout << tMax('a', 'z') << "\n";
    // 每一行都实例化出一份全新代码：int 版、double 版、char 版各一份
    std::cout << "（编译期生成的实例见文末【证据 A】的 nm 符号表）\n";

    // ========== 4. 模板与重载共存时的解析 ==========
    std::cout << "\n========== 4. 模板 vs 普通函数 ==========\n";
    // myMax(3,5)：普通函数 int,int 精确匹配；模板 T=int 也精确匹配。
    // 匹配等级相同 → 【非模板优先】→ 普通函数胜出
    std::cout << "myMax(3, 5)  → ";
    std::cout << myMax(3, 5) << "\n";
    // myMax('a','z')：普通函数需要 char→int 提升；模板 T=char 是【精确匹配】。
    // 精确匹配 > 提升 → 模板胜出（上一段刚演示过 T=char 版本）
    std::cout << "myMax('a','z')→ ";
    std::cout << myMax('a', 'z') << "\n";
    // myMax(2.5,1.8)：普通函数需要 double→int 转换；模板 T=double 精确 → 模板胜出
    std::cout << "myMax(2.5,1.8)→ ";
    std::cout << myMax(2.5, 1.8) << "\n";
    // 结论：非模板在同等级下优先；但模板能给出精确匹配时，模板胜出
    std::cout << "（规则：同匹配等级选非模板；模板只有匹配得【更精确】才胜出）\n";

    // ========== 5. 显式指定模板实参 + 显式实例化 ==========
    std::cout << "\n========== 5. 显式指定与显式实例化 ==========\n";
    // myMax(3, 3.14) 直接调用会编译失败：T 无法同时推导为 int 和 double
    // （真实报错见文末【证据 D】）
    // 解决办法：显式指定 T=double —— int 实参 3 按规则转成 double 3.0
    std::cout << "myMax<double>(3, 3.14) → ";
    std::cout << myMax<double>(3, 3.14) << "\n";
    // 本文件第 ④ 节显式实例化了 myMax(long,long)：
    // 程序一次都没调用 long 版本，但 nm 符号表里会有一个 long 实例
    std::cout << "（显式实例化 myMax(long,long)：即使不被调用也已生成代码，\n"
                 "  见文末【证据 A】符号表 _Z5myMaxIlET_S0_S0_）\n";

    return 0;  // 正常退出
}
// ============================================================================
// 运行结果与解析（全部为真实编译运行所得，原样粘贴）：
//
// 【0】编译：g++ -std=c++17 -Wall -Wextra -pedantic 03_函数重载与模板.cpp -o /tmp/03_函数重载与模板.bin
//   退出码 0，零警告（stdout/stderr 均无输出）。
//
// 【1】运行（退出码 0）：
//   ========== 1. 重载：参数列表必须不同 ==========
//   show(int)    收到 5
//   show(double) 收到 5.5
//   注：仅返回类型不同的两个函数无法重载（文末【证据 B】实测报错）
//   ========== 2. 匹配等级（精确 / 提升 / 转换） ==========
//   rank2(int)    收到 5
//   rank2(double) 收到 5.5
//   rank2(int)    收到 97
//   （匹配等级标准：精确匹配 > 提升 > 转换，见 [over.match.best]）
//   ========== 3. 模板实参推导 ==========
//   tMax(3, 5)   → 模板实例 [T tMax(T, T) [with T = int]] 返回 5
//   tMax(2.5,1.8)→ 模板实例 [T tMax(T, T) [with T = double]] 返回 2.5
//   tMax('a','z')→ 模板实例 [T tMax(T, T) [with T = char]] 返回 z
//   （编译期生成的实例见文末【证据 A】的 nm 符号表）
//   ========== 4. 模板 vs 普通函数 ==========
//   myMax(3, 5)  → 普通函数  [int myMax(int, int)] 返回 5
//   myMax('a','z')→ 模板实例  [T myMax(T, T) [with T = char]] 返回 z
//   myMax(2.5,1.8)→ 模板实例  [T myMax(T, T) [with T = double]] 返回 2.5
//   （规则：同匹配等级选非模板；模板只有匹配得【更精确】才胜出）
//   ========== 5. 显式指定与显式实例化 ==========
//   myMax<double>(3, 3.14) → 模板实例  [T myMax(T, T) [with T = double]] 返回 3.14
//   （显式实例化 myMax(long,long)：即使不被调用也已生成代码，
//     见文末【证据 A】符号表 _Z5myMaxIlET_S0_S0_）
//
//   逐行解析：
//   · 第 1 段：show(5) 与 show(5.5) 在编译期分别绑定到两个不同的函数实体，
//     重载 = "同名不同参"，调用分流发生在编译期，零运行期开销。
//   · 第 2 段：rank2('a') 选中 rank2(int) 且实参变成 97 —— char→int 是
//     "整型提升"（保值），char→double 是"浮点/整型转换"（等级更低），
//     标准规定提升优先于转换，所以 int 版胜出。若没有匹配等级机制，
//     这类调用要么报错要么行为随机。
//   · 第 3 段：__PRETTY_FUNCTION__ 把模板实例的签名打印出来，
//     [with T = int] / [with T = double] / [with T = char] 说明 T 被
//     分别推导成三种类型 —— 一次书写、三份代码，这就是模板的本质。
//   · 第 4 段：同一个 myMax(3,5)：普通函数与模板都能精确匹配，按标准
//     [over.match.best] 的规则"同等级非模板优先"，普通函数胜出；而
//     'a','z' 与 2.5,1.8 时普通函数只能靠提升/转换，模板给出精确匹配
//     → 模板胜出。模板与普通函数共存时，决议规则是"先比等级、同等级
//     再偏向非模板"。
//   · 第 5 段：myMax<double>(3, 3.14) 显式指定 T，绕过推导失败；
//     3 被转成 3.0 参与比较，结果 3.14 —— 显式指定把"推导"变成"指定"。
//
// 【证据 A】模板实例化在编译期生成代码（nm 符号表，真实输出）：
//   $ nm /tmp/03_函数重载与模板.bin | grep -E 'tMax|myMax'
//   0000000000001780 W _Z4tMaxIiET_S0_S0_      ← tMax<int> 实例（第 3 段调用处生成）
//   00000000000017e7 W _Z4tMaxIdET_S0_S0_      ← tMax<double> 实例
//   000000000000185a W _Z4tMaxIcET_S0_S0_      ← tMax<char> 实例
//   00000000000012f5 T _Z5myMaxii              ← 普通函数 myMax(int,int)（强符号 T）
//   00000000000018c8 W _Z5myMaxIcET_S0_S0_     ← myMax<char> 模板实例
//   0000000000001936 W _Z5myMaxIdET_S0_S0_     ← myMax<double> 模板实例
//   0000000000001713 W _Z5myMaxIlET_S0_S0_     ← myMax<long> 实例（显式实例化，从未被调用！）
//   解析（两个关键事实）：
//   a) 模板实例符号全是【W 弱符号】，普通函数是【T 强符号】—— 弱符号让
//      同一个模板实例可以在多个翻译单元重复生成，链接器自动合并，不会
//      冲突；这是"模板定义放头文件"能工作的底层机制。
//   b) 对比 tMax 与 myMax：tMax 有 int 实例，myMax【没有】int 实例 ——
//      因为 myMax(3,5) 被普通函数截胡，模板 int 版本从未被实例化；
//      而 myMax<long> 从未被调用却有符号 —— 显式实例化强制生成。
//      两件事合起来证明：模板实例化是"按需发生"的编译期代码生成，
//      用到的类型才生成、显式要求的类型强制生成。
//
// 【证据 B】仅返回类型不同不能重载：
//   $ echo 'int dup(int){return 1;} double dup(int){return 2.0;} int main(){return 0;}' | g++ -x c++ -fsyntax-only -std=c++17 -
//   <stdin>:1:32: error: ambiguating new declaration of 'double dup(int)'
//   <stdin>:1:5: note: old declaration 'int dup(int)'
//   解析：调用 dup(5) 时编译器无法只凭返回类型决定用哪个 —— 返回类型
//   不算重载依据。C++ 里同名函数只能靠【参数列表】区分。
//
// 【证据 C】重载决议歧义（两个候选都是"转换"，同级无法区分）：
//   $ echo 'void amb(long){} void amb(double){} int main(){amb(5);}' | g++ -x c++ -fsyntax-only -std=c++17 -
//   <stdin>: In function 'int main()':
//   <stdin>:1:51: error: call of overloaded 'amb(int)' is ambiguous
//   <stdin>:1:51: note: there are 2 candidates
//   <stdin>:1:6: note: candidate 1: 'void amb(long int)'
//   <stdin>:1:23: note: candidate 2: 'void amb(double)'
//   解析：int→long 与 int→double 都是"标准转换"（同级），没有谁更好，
//   重载决议放弃 —— 编译错误。工程启示：重载设计要避免"转换后撞车"。
//
// 【证据 D】模板推导失败（T 冲突）：
//   $ echo 'template<typename T> T myMax(T a,T b){return a>b?a:b;} int main(){myMax(3, 3.14);}' | g++ -x c++ -fsyntax-only -std=c++17 -
//   <stdin>: In function 'int main()':
//   <stdin>:1:72: error: no matching function for call to 'myMax(int, double)'
//   <stdin>:1:72: note: there is 1 candidate
//   <stdin>:1:24: note: candidate 1: 'template<class T> T myMax(T, T)'
//   <stdin>:1:24: note: template argument deduction/substitution failed:
//   <stdin>:1:72: note:   deduced conflicting types for parameter 'T' ('int' and 'double')
//   解析：模板要求两个实参推导出【同一个 T】，int 与 double 冲突 → 推导
//   失败。解决办法就是第 5 段的显式指定：myMax<double>(3, 3.14)。
// ============================================================================
