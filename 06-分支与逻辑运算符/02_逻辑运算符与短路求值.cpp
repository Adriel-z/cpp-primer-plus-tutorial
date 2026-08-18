/*
 * ============================================================
 *  文件名：02_逻辑运算符与短路求值.cpp
 *  知识点：逻辑运算符 && || ! 与三元运算符 ?:，
 *          核心是"短路求值"（short-circuit evaluation）：
 *          && 左侧为 false 时右侧不执行；|| 左侧为 true 时右侧不执行
 *  学习目标：
 *    1. 用"副作用计数"证明短路求值确实发生（右侧代码根本没执行）
 *    2. 把短路用在真实防护上：除零保护、数组越界保护、指针判空再解引用
 *    3. 理解优先级：&& 高于 ||（a || b && c 实为 a || (b && c)）
 *    4. 会用 ! 与 ?:，并避开双重否定与嵌套三元陷阱
 *  编译运行（零警告要求）：
 *    g++ -std=c++17 -Wall -Wextra -pedantic 02_逻辑运算符与短路求值.cpp -o /tmp/02_逻辑运算符与短路求值.bin
 *    /tmp/02_逻辑运算符与短路求值.bin
 *  ⚠ 唯一保留的警告（教学需要，规格书允许）：
 *    编译会报一条 -Wparentheses 警告，指向 [6] 的 a || b && c——
 *    编译器建议在 && 两侧加括号。这条警告本身就是"优先级坑"演示的
 *    一部分：连编译器都在提醒"&& 高于 || 容易看错"。
 * ============================================================
 */
#include <iostream>
#include <string>

using std::cout;
using std::endl;
using std::string;

static int side_effect_count = 0;    // 全局副作用计数器：谁被求值，谁就 +1

// 探针函数：每次被调用就自增计数并打印，用于"抓现行"——
// 短路求值发生时，右侧的 probe 不会被调用，计数就不会增加
static bool probe(const char* name, bool value) {
    ++side_effect_count;                                   // 副作用：修改全局变量
    cout << "    [执行了] " << name << " 求值，返回 "
         << (value ? "true" : "false") << endl;
    return value;
}

/* ---------- 1. && 短路：左侧 false → 右侧不执行 ---------- */
static void demo_and_short_circuit() {
    cout << "===== [1] && 短路：左侧为 false 时右侧不执行 =====" << endl;
    side_effect_count = 0;                                  // 清零再测
    bool r1 = probe("左侧", false) && probe("右侧", true);
    cout << "  r1 = " << (r1 ? "true" : "false")
         << "，副作用计数 = " << side_effect_count
         << "（只有 1：右侧 probe 从未被调用 → 短路铁证）" << endl;

    side_effect_count = 0;                                  // 对照组：左侧为真
    bool r2 = probe("左侧", true) && probe("右侧", true);
    cout << "  r2 = " << (r2 ? "true" : "false")
         << "，副作用计数 = " << side_effect_count
         << "（是 2：左侧为真，必须求值右侧才能定结果）" << endl;
}

/* ---------- 2. || 短路：左侧 true → 右侧不执行 ---------- */
static void demo_or_short_circuit() {
    cout << "===== [2] || 短路：左侧为 true 时右侧不执行 =====" << endl;
    side_effect_count = 0;
    bool r1 = probe("左侧", true) || probe("右侧", true);
    cout << "  r1 = " << (r1 ? "true" : "false")
         << "，副作用计数 = " << side_effect_count
         << "（只有 1：左侧已定真，右侧被跳过）" << endl;

    side_effect_count = 0;                                  // 对照组：左侧为假
    bool r2 = probe("左侧", false) || probe("右侧", false);
    cout << "  r2 = " << (r2 ? "true" : "false")
         << "，副作用计数 = " << side_effect_count
         << "（是 2：左侧为假，必须看右侧）" << endl;
}

/* ---------- 3. 真实场景：除零防护（&& 先查后算） ---------- */
static void demo_safe_divide() {
    cout << "===== [3] 真实场景：除零防护 =====" << endl;
    // 数据对：(被除数, 除数)。第二对除数为 0，模拟脏数据
    const int pairs[][2] = {{100, 5}, {100, 0}};
    for (const auto& pair : pairs) {
        int num = pair[0];
        int den = pair[1];
        // 关键：den != 0 为 false 时，num / den 根本不会被求值，
        // 整数除零的 SIGFPE（8 号信号）就永远不会触发。
        // 若调换顺序写成 num / den != 0 && …，第二对数据直接崩。
        if (den != 0 && num / den > 10) {
            cout << "  " << num << "/" << den << " = " << num / den
                 << " > 10（整除正常）" << endl;
        } else {
            cout << "  " << num << "/" << den << "：分母为 0 或商 ≤ 10，"
                 << "未执行除法，程序安全继续" << endl;
        }
    }
    cout << "  （整数除零实测触发 SIGFPE(8 号信号)：exit=136，中文 locale 显示\"浮点异常（核心已转储）\"）" << endl;
}

/* ---------- 4. 真实场景：数组越界防护（&& 从左到右短路） ---------- */
static void demo_range_check() {
    cout << "===== [4] 真实场景：数组越界防护 =====" << endl;
    int arr[5] = {10, 20, 30, 40, 50};      // 合法下标 0~4
    const int target = 30;
    for (int i = 0; i <= 6; ++i) {          // 故意多查 5、6 两个越界下标
        // i < 5 为 false 时，arr[i] 不会被求值 → 越界读被短路拦下。
        // 若顺序颠倒（arr[i] == target && i < 5），i=5 时先读 arr[5]
        // ——下标越界是未定义行为，GCC -O2 下可能读到相邻内存或崩溃。
        if (i >= 0 && i < 5 && arr[i] == target) {
            cout << "  在下标 " << i << " 找到目标 " << target << endl;
        } else if (i < 5) {
            cout << "  arr[" << i << "]=" << arr[i] << " 不是目标" << endl;
        } else {
            cout << "  下标 " << i << " 越界：短路保护生效，未访问 arr[" << i << "]" << endl;
        }
    }
}

/* ---------- 5. ! 取反与 ?: 三元运算符 ---------- */
static void demo_not_and_ternary() {
    cout << "===== [5] ! 取反 与 ?: 三元运算符 =====" << endl;
    bool ok = false;
    cout << "  ok = false，!ok = " << (!ok ? "true" : "false")
         << "（单目 ! 把 bool 取反）" << endl;

    // 双重否定陷阱：!!x 只是把 x 转成 bool（0→false，非 0→true），
    // 不等于 x 本身。比如 !!(-5) 是 true，而 -5 不是 true。
    int x = -5;
    cout << "  !!(-5) = " << (!!x ? "true" : "false")
         << "，但 -5 本身不是 true —— 双重否定不等于原值，慎写" << endl;

    // ?: 三元：cond ? 真值 : 假值，本质是"表达式级 if-else"
    int score = 61;
    const char* pass = (score >= 60) ? "及格" : "不及格";
    cout << "  分数 " << score << " → " << pass << endl;

    // 嵌套三元可读性坑：虽然合法，但三层以上极难读，
    // 工程规范（如 Google C++ Style）禁止嵌套三元，改用 if-else 或函数
    int hour = 13;
    const char* greeting = (hour < 12) ? "早上好"
                         : (hour < 18) ? "下午好"
                                       : "晚上好";
    cout << "  13 点 → " << greeting << "（嵌套三元：可读性已明显下降）" << endl;
}

/* ---------- 6. 优先级坑：&& 高于 || ---------- */
static void demo_precedence() {
    cout << "===== [6] 优先级：&& 高于 || =====" << endl;
    bool a = true, b = false, c = false;
    bool r = a || b && c;       // C++ 规则：&& 先结合 → a || (b && c)
    bool naive = (a || b) && c; // 若按"从左到右"直觉 → (a||b) && c
    cout << "  a=true b=false c=false" << endl;
    cout << "  a || b && c   = " << (r ? "true" : "false")
         << "  ← 实际是 a || (b && c) = true || false = true" << endl;
    cout << "  (a || b) && c = " << (naive ? "true" : "false")
         << "  ← 错误直觉会得到 false" << endl;
    cout << "  → 两者结果不同：表达式含义随优先级改变，混用 && || 时必须加括号" << endl;

    // 逻辑运算符优先级速查（C++ 标准附录 A，与 C 一致，从高到低）：
    //   !   >   算术(+,-,*,/)   >   关系(<,<=,>,>=)   >   相等(==,!=)
    //   >   &&   >   ||   >   赋值(=,+=,…)
    // 记住口诀：! 最高，&& 高于 ||，赋值最低。
    // 附带一个著名坑：位运算 & 比 == 低，
    //   if (x & mask == value) 实际是 if (x & (mask == value))，
    //   判位必须写 if ((x & mask) == value)。
    cout << "  （位运算坑：& 低于 ==，判位必须写 (x & mask) == value）" << endl;
}

/* ---------- 7. 防御性编程：先判空再解引用 ---------- */
struct Node {                       // 单链表节点：值 + 下一节点指针
    int value;
    Node* next;
};

// 遍历链表，累加所有"正数节点的值"。
// p 可能为 nullptr（空链表 / 走到表尾），所以解引用前必须判空——
// 这正是 && 短路的经典工业用法：p && p->value > 0
static int sum_positive(Node* head) {
    int sum = 0;
    for (Node* p = head; p != nullptr; p = p->next) {
        if (p && p->value > 0) {     // p 为 null 时短路，p->value 不求解
            sum += p->value;         // 只有 p 非空才解引用
        }
    }
    return sum;
}

static void demo_ptr_guard() {
    cout << "===== [7] 防御性编程：先判空再解引用（&& 短路） =====" << endl;
    Node n3{7, nullptr};      // 表尾：next 为 nullptr
    Node n2{-5, &n3};         // 负值节点
    Node n1{3, &n2};          // 表头：3 → -5 → 7
    cout << "  链表 3 → -5 → 7 的正数和 = " << sum_positive(&n1) << endl;
    cout << "  空链表（head=nullptr）的正数和 = " << sum_positive(nullptr)
         << "（判空短路，安全返回 0，不崩溃）" << endl;
    cout << "  （去掉判空则空指针解引用：mmap_min_addr=65536 保护页 → SIGSEGV(11 号信号)：exit=139，中文 locale 显示\"段错误（核心已转储）\"）" << endl;
}

int main() {
    // 依次运行全部演示：先看短路证据，再看短路的三处真实防护，
    // 然后是 !、?:、优先级坑，最后是指针判空的防御性编程
    demo_and_short_circuit();
    demo_or_short_circuit();
    demo_safe_divide();
    demo_range_check();
    demo_not_and_ternary();
    demo_precedence();
    demo_ptr_guard();
    return 0;    // 正常退出码 0
}

/*
 * ============================================================
 *  运行结果与解析（真实编译运行，输出原样粘贴）
 *  ------------------------------------------------------------
 *  编译命令：
 *    g++ -std=c++17 -Wall -Wextra -pedantic 02_逻辑运算符与短路求值.cpp -o /tmp/02_逻辑运算符与短路求值.bin
 *  运行命令：
 *    /tmp/02_逻辑运算符与短路求值.bin
 *
 *  实际输出：
 *  ===== [1] && 短路：左侧为 false 时右侧不执行 =====
 *      [执行了] 左侧 求值，返回 false
 *      r1 = false，副作用计数 = 1（只有 1：右侧 probe 从未被调用 → 短路铁证）
 *      [执行了] 左侧 求值，返回 true
 *      [执行了] 右侧 求值，返回 true
 *      r2 = true，副作用计数 = 2（是 2：左侧为真，必须求值右侧才能定结果）
 *  ===== [2] || 短路：左侧为 true 时右侧不执行 =====
 *      [执行了] 左侧 求值，返回 true
 *      r1 = true，副作用计数 = 1（只有 1：左侧已定真，右侧被跳过）
 *      [执行了] 左侧 求值，返回 false
 *      [执行了] 右侧 求值，返回 false
 *      r2 = false，副作用计数 = 2（是 2：左侧为假，必须看右侧）
 *  ===== [3] 真实场景：除零防护 =====
 *    100/5 = 20 > 10（整除正常）
 *    100/0：分母为 0 或商 ≤ 10，未执行除法，程序安全继续
 *    （整数除零实测触发 SIGFPE(8 号信号)：exit=136，中文 locale 显示"浮点异常（核心已转储）"）
 *  ===== [4] 真实场景：数组越界防护 =====
 *    arr[0]=10 不是目标
 *    arr[1]=20 不是目标
 *    在下标 2 找到目标 30
 *    arr[3]=40 不是目标
 *    arr[4]=50 不是目标
 *    下标 5 越界：短路保护生效，未访问 arr[5]
 *    下标 6 越界：短路保护生效，未访问 arr[6]
 *  ===== [5] ! 取反 与 ?: 三元运算符 =====
 *    ok = false，!ok = true（单目 ! 把 bool 取反）
 *    !!(-5) = true，但 -5 本身不是 true —— 双重否定不等于原值，慎写
 *    分数 61 → 及格
 *    13 点 → 下午好（嵌套三元：可读性已明显下降）
 *  ===== [6] 优先级：&& 高于 || =====
 *    a=true b=false c=false
 *    a || b && c   = true  ← 实际是 a || (b && c) = true || false = true
 *    (a || b) && c = false  ← 错误直觉会得到 false
 *    → 两者结果不同：表达式含义随优先级改变，混用 && || 时必须加括号
 *    （位运算坑：& 低于 ==，判位必须写 (x & mask) == value）
 *  ===== [7] 防御性编程：先判空再解引用（&& 短路） =====
 *    链表 3 → -5 → 7 的正数和 = 10
 *    空链表（head=nullptr）的正数和 = 0（判空短路，安全返回 0，不崩溃）
 *    （去掉判空则空指针解引用：mmap_min_addr=65536 保护页 → SIGSEGV(11 号信号)：exit=139，中文 locale 显示"段错误（核心已转储）"）
 *  ------------------------------------------------------------
 *  逐段解析：
 *  [1] 计数=1：右侧 probe 的调用语句被整体跳过——这不是"优化"，而是
 *      语言规则：&& 结果已由左侧 false 决定，右侧不求值。
 *      对照计数=2 证明：左侧为 true 时右侧必须执行。
 *  [2] || 镜像对称：左侧 true 定结果 → 右侧跳过；左侧 false → 右侧执行。
 *  [3] 第二对 (100,0)：den != 0 为 false，num / den 未求值，无 SIGFPE；
 *      若把顺序写成 num / den > 10 && den != 0，第一件事就是整数除零崩溃。
 *  [4] i=0,1,3,4 打印"不是目标"，i=2 命中目标 30；i=5、6 时第一个
 *      if 里 i < 5 为 false，arr[i] 未被求值（短路），else if 分支的
 *      arr[5]/arr[6] 同样被 i < 5 拦下，只打印"越界"提示——程序全程
 *      无越界读，无未定义行为。若把条件顺序颠倒成
 *      arr[i] == target && i < 5，i=5 时第一件事就是读 arr[5]（UB）。
 *  [5] !!(-5)=true 而 -5 不是 true：!! 只是"非零→true"的 bool 化，
 *      双重否定并不还原原值（尤其对非 0/1 的整数）。
 *  [6] 同一表达式两种解读得到 true 与 false：&& 高于 || 是语言规则，
 *      不是建议——混用必须加括号。位运算 & 低于 == 同理。
 *  [7] 正数和 = 3+7 = 10（跳过 -5）；空链表返回 0 而非崩溃——
 *      for 循环条件 p != nullptr 本身就是第一次判空，
 *      函数体里 if (p && …) 是第二重保护（防御性编程纵深）。
 *      mmap_min_addr=65536 实测自 /proc/sys/vm/mmap_min_addr，
 *      空指针解引用 = 访问地址 0 = 命中保护页 → SIGSEGV。
 * ============================================================
 */
