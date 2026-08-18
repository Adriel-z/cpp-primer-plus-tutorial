/*
 * ============================================================
 * 07_指针与结构体.cpp —— 结构体指针、-> 与链表初体验
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 4 章 复合类型 —— 指针与结构体
 * 学习目标：
 *   1. 掌握结构体指针与 -> 成员访问运算符
 *   2. 理解"结构体数组 + 指针遍历"的用法
 *   3. 亲手实现最简单的单链表：new 创建节点、指针串联、遍历、释放
 *      （链表是后续数据结构与动态内存章节的基础，也是面试必考）
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 07_指针与结构体.cpp -o /tmp/p07
 *   /tmp/p07
 * ============================================================
 */
#include <iostream>

// 定义结构体：一个"人"记录
struct Person {
    const char* name;    // 姓名（指向字符串字面量，只读）
    int age;             // 年龄
};

// 定义链表节点：数据 + 指向下一个节点的指针
struct Node {
    int data;            // 节点数据
    Node* next;          // 指向下一个节点（最后一个节点为 nullptr）
};

int main() {
    // ---------- 1. 结构体指针与 -> ----------
    Person alice = {"Alice", 30};
    Person* pPerson = &alice;            // 指向结构体的指针

    // 通过指针访问成员，必须用 ->（箭头）运算符：
    // p->name 等价于 (*p).name（先解引用再取成员）
    std::cout << "pPerson->name = " << pPerson->name << '\n';
    std::cout << "(*pPerson).age = " << (*pPerson).age << '\n';   // 等价的写法

    // 通过指针修改成员（指针不是 const 的情况下）
    pPerson->age = 31;
    std::cout << "修改后 alice.age = " << alice.age << '\n';

    // ---------- 2. 结构体数组 + 指针遍历 ----------
    Person people[3] = {{"Bob", 22}, {"Carol", 27}, {"Dave", 35}};
    std::cout << "结构体数组遍历: ";
    for (Person* p = people; p != people + 3; ++p) {
        // p 是 Person*，p+1 前进 sizeof(Person) 字节 —— 指针算术对结构体同样适用
        std::cout << p->name << "(" << p->age << ") ";
    }
    std::cout << '\n';

    // ---------- 3. 单链表：动态数据结构 ----------
    // 数组的大小固定；链表用"指针串联节点"，可以随时在堆上创建新节点 ——
    // 这是指针最强大的用途之一：构建动态数据结构
    Node* head = nullptr;                // 头指针，初始为空链表

    // 头插法：每次把新节点插到链表头部（顺序会反转）
    for (int i = 1; i <= 3; ++i) {
        Node* newNode = new Node;        // 在堆上创建节点
        newNode->data = i * 10;          // 填入数据 10, 20, 30
        newNode->next = head;            // 新节点指向原来的头
        head = newNode;                  // 更新头指针
    }

    // 遍历链表：从 head 出发，顺着 next 一路走到 nullptr
    std::cout << "链表内容（头插法，顺序反转）: ";
    for (Node* cur = head; cur != nullptr; cur = cur->next) {
        std::cout << cur->data << ' ';
    }
    std::cout << '\n';

    // 统计节点个数
    int count = 0;
    for (Node* cur = head; cur != nullptr; cur = cur->next) {
        ++count;
    }
    std::cout << "链表节点数 = " << count << '\n';

    // ---------- 4. 释放链表：逐个 delete，防止内存泄漏 ----------
    // 必须先保存 next，再 delete 当前节点（否则 next 也随节点一起没了）
    while (head != nullptr) {
        Node* tmp = head;                // 先记下当前节点
        head = head->next;               // 头指针移到下一个
        delete tmp;                      // 再释放当前节点
    }
    std::cout << "链表已全部释放，head = " << (head == nullptr ? "nullptr" : "?") << '\n';

    // 为什么需要动态数据结构？真实场景：用户数量、网络包数量在运行时才确定，
    // 栈上的固定数组无法应对；堆 + 指针让程序能处理"任意多"的数据。
    std::cout << "小结：-> 访问成员；链表 = 指针把散落的堆节点串起来。\n";
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：g++ -std=c++17 -Wall -Wextra -pedantic 07_指针与结构体.cpp -o /tmp/p07
   运行输出（本机实测）：
   pPerson->name = Alice
   (*pPerson).age = 30
   修改后 alice.age = 31
   结构体数组遍历: Bob(22) Carol(27) Dave(35)
   链表内容（头插法，顺序反转）: 30 20 10
   链表节点数 = 3
   链表已全部释放，head = nullptr
   小结：-> 访问成员；链表 = 指针把散落的堆节点串起来。

   逐行解析（结合知识点）：
   - "pPerson->name = Alice" 与 "(*pPerson).age = 30"：-> 就是"解引用 + 取成员"的缩写，
     两种写法完全等价；-> 是访问结构体指针成员的唯一正道。
   - "修改后 alice.age = 31"：通过指针 pPerson->age = 31 修改了 alice 本体，
     再次印证"指针操作的是原数据"。
   - "结构体数组遍历: Bob(22) Carol(27) Dave(35)"：p 是 Person*，p+1 前进 sizeof(Person) 字节，
     指针算术对任意类型一致有效（这里 Person 含对齐，见 04 文件夹的 sizeof 实测）。
   - "链表内容（头插法，顺序反转）: 30 20 10"：插入顺序是 10,20,30，输出是 30,20,10——
     头插法把新节点顶到头部，因此顺序反转。链表 = 堆上分散的节点 + 指针串联，
     与数组的连续内存形成鲜明对比。
   - "链表节点数 = 3"：遍历统计——从 head 走到 nullptr 的步数。
   - "链表已全部释放，head = nullptr"：释放时必须先保存 next 再 delete 当前节点；
     全部释放后 head 为 nullptr，链表回到"空"状态，无泄漏。
     这正是"new/delete 配对"在真实数据结构中的落地。 */
