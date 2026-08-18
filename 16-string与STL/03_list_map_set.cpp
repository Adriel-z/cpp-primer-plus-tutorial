// ============================================================================
// 文件：03_list_map_set.cpp
// 知识点：《C++ Primer Plus》第 16 章 —— list / map / set 容器
//         list 链表特有操作（splice/merge/unique）、map 的 operator[] 陷阱与
//         find 判存在、set 去重、容器复杂度总表、range-based for 遍历
// 学习目标：
//   1. 掌握 list：双向链表，任意位置插入 O(1)；splice/merge/unique 等
//      链表"指针重接"专属操作
//   2. 掌握 map：operator[] 会自动插入不存在的键（读变写陷阱）；
//      判存在必须用 find()/count()，二者都不插入
//   3. 掌握 set：插入重复元素自动去重，迭代按 key 升序
//   4. 建立容器复杂度总表：用真实 O 复杂度指导"选哪个容器"
//   5. range-based for 的本质：编译器展开成 begin()/end() 迭代器循环
// 编译运行：
//   g++ -std=c++17 -Wall -Wextra -pedantic 03_list_map_set.cpp -o /tmp/03_list_map_set.bin
//   /tmp/03_list_map_set.bin
// ============================================================================

#include <iostream>  // std::cout / std::endl
#include <iterator>  // std::advance：把迭代器向前推进 n 步（list 上 O(n)）
#include <list>      // std::list 双向链表
#include <map>       // std::map 红黑树（键有序）
#include <set>       // std::set 红黑树（值唯一且有序）
#include <string>    // std::string 键类型

int main() {
    // -------------------------------------------------------------------
    // 一、list：双向链表，任意位置插入/删除 O(1)
    // -------------------------------------------------------------------
    std::list<int> l1 = {1, 2, 3};        // 列表初始化
    l1.push_back(4);                      // 尾部插入 O(1)
    l1.push_front(0);                     // 头部插入 O(1)——vector 做不到（O(n)）
    std::cout << "l1: ";
    for (int n : l1) std::cout << n << " ";   // 0 1 2 3 4
    std::cout << "（front=" << l1.front() << " back=" << l1.back() << "）\n";
    // list 没有 operator[]：要访问第 k 个元素只能一步步走，O(n)
    auto it = l1.begin();
    std::advance(it, 3);                  // 前进 3 步 → 指向 3（O(n)）
    std::cout << "advance 3 步后 *it = " << *it << "\n";

    // splice：把一个 list 的节点"整体搬"进另一个，只改指针，O(1)
    std::list<int> l2 = {100, 200};
    l1.splice(l1.begin(), l2);            // 把 l2 的所有节点搬到 l1 开头
    std::cout << "splice 后 l1: ";
    for (int n : l1) std::cout << n << " ";   // 100 200 0 1 2 3 4
    std::cout << "，l2 变空: size=" << l2.size() << "\n";

    // merge：两个"已排序"的 list 合并，结果仍有序，O(n)（同样是搬节点）
    std::list<int> a = {1, 3, 5};
    std::list<int> b = {2, 4, 6};
    a.merge(b);                           // 要求双方都已排序（按 operator<）
    std::cout << "merge 后 a: ";
    for (int n : a) std::cout << n << " ";   // 1 2 3 4 5 6
    std::cout << "\n";

    // unique：删除"相邻重复"，只保留一个；remove：按值删除所有匹配项
    std::list<int> dup = {1, 1, 2, 2, 2, 3, 1};
    dup.sort();                           // 先排序，让相同的值相邻（list 自带 sort）
    dup.unique();                         // 删除相邻重复 → 只剩 1 2 3
    dup.remove(2);                        // 删除所有值为 2 的节点
    std::cout << "sort+unique+remove 后: ";
    for (int n : dup) std::cout << n << " ";   // 1 3
    std::cout << "\n";
    // 注意：list::remove 是"真删除"（节点直接摘掉），而 <algorithm> 的
    // std::remove 只是把元素挪到末尾、不改变 size——后者见 04 例程的
    // remove-erase 惯用法。同名函数，行为不同，这是 STL 的经典坑。

    // -------------------------------------------------------------------
    // 二、map：红黑树，键值对，按键有序，操作 O(log n)
    // -------------------------------------------------------------------
    std::map<std::string, int> score;     // 键=姓名，值=分数
    score.insert({"Alice", 90});          // insert：已存在则什么都不做
    score.insert(std::make_pair("Bob", 85));
    score["Carol"] = 88;                  // operator[]：不存在则插入，存在则更新
    std::cout << "map 大小 = " << score.size() << "\n";   // 3

    // ★ operator[] 陷阱：读不存在的键也会"自动插入"！
    int v = score["David"];               // David 不存在 → 插入 (David, 0) 再取值
    std::cout << "score[\"David\"] 读到了 " << v
              << "，但 map 大小变成 " << score.size() << "（被插入了！）\n";
    // 判断"键是否存在"的正确姿势：find() / count()，两者都不会插入
    if (score.find("Eve") == score.end())
        std::cout << "find(\"Eve\") == end() → Eve 不存在（find 不插入）\n";
    std::cout << "count(\"Alice\") = " << score.count("Alice")
              << "（map 中键唯一，结果只会是 0 或 1）\n";

    // map 的迭代按键升序（红黑树中序遍历），range-based for 展开成
    // begin()/end() 迭代器循环，元素是 pair<const Key, Value>
    std::cout << "map 内容（按键升序）: ";
    for (const auto& kv : score)
        std::cout << kv.first << "=" << kv.second << " ";
    std::cout << "\n";

    // -------------------------------------------------------------------
    // 三、set：红黑树，值唯一且有序，去重神器
    // -------------------------------------------------------------------
    std::set<int> s;
    for (int n : {5, 3, 8, 3, 1, 5, 8, 7})  // 8 个数里有大量重复
        s.insert(n);                        // 重复的 3/5/8 只保留一个
    std::cout << "set 大小 = " << s.size() << "（8 个输入去重后剩 5 个），内容: ";
    for (int n : s) std::cout << n << " ";  // 1 3 5 7 8（自动升序）
    std::cout << "\n";
    std::cout << "set.find(7) != end() ? " << (s.find(7) != s.end())
              << "（set 也有 find/count/erase，全部 O(log n)）\n";

    // -------------------------------------------------------------------
    // 四、容器复杂度总表（真实行业数据，指导"选哪个容器"）
    // -------------------------------------------------------------------
    std::cout << "\n=== 容器复杂度总表（均摊复杂度） ===\n";
    std::cout << "vector      随机访问 O(1) | 尾部插入 O(1)* | 中部插入 O(n) | 查找 O(n)\n";
    std::cout << "list        随机访问 O(n) | 任意位置插入 O(1) | 查找 O(n) | 排序 O(n log n)\n";
    std::cout << "map/set     无随机访问    | 查找/插入/删除 全部 O(log n)\n";
    std::cout << "unordered_* 无随机访问    | 查找/插入/删除 均摊 O(1)（无序）\n";
    std::cout << "* vector 尾部插入偶尔扩容搬移全部元素，摊到每次就是常数\n";
    std::cout << "选型口诀：要下标访问选 vector；要频繁中部插入/删除选 list；\n";
    std::cout << "        要按键查找且有序选 map/set；只要快速查找不管顺序选 unordered_*\n";

    return 0;
}

// ============================================================================
// 运行结果与解析（本机 g++ 15.2 / Ubuntu 26.04 / x86-64 实测输出）
// ============================================================================
// l1: 0 1 2 3 4 （front=0 back=4）
// advance 3 步后 *it = 3
// splice 后 l1: 100 200 0 1 2 3 4 ，l2 变空: size=0
// merge 后 a: 1 2 3 4 5 6
// sort+unique+remove 后: 1 3
// map 大小 = 3
// score["David"] 读到了 0，但 map 大小变成 4（被插入了！）
// find("Eve") == end() → Eve 不存在（find 不插入）
// count("Alice") = 1（map 中键唯一，结果只会是 0 或 1）
// map 内容（按键升序）: Alice=90 Bob=85 Carol=88 David=0
// set 大小 = 5（8 个输入去重后剩 5 个），内容: 1 3 5 7 8
// set.find(7) != end() ? 1（set 也有 find/count/erase，全部 O(log n)）
//
// === 容器复杂度总表（均摊复杂度） ===
// vector      随机访问 O(1) | 尾部插入 O(1)* | 中部插入 O(n) | 查找 O(n)
// list        随机访问 O(n) | 任意位置插入 O(1) | 查找 O(n) | 排序 O(n log n)
// map/set     无随机访问    | 查找/插入/删除 全部 O(log n)
// unordered_* 无随机访问    | 查找/插入/删除 均摊 O(1)（无序）
// * vector 尾部插入偶尔扩容搬移全部元素，摊到每次就是常数
// 选型口诀：要下标访问选 vector；要频繁中部插入/删除选 list；
//         要按键查找且有序选 map/set；只要快速查找不管顺序选 unordered_*
// ============================================================================
// 逐行解析：
// 1. list：push_front 在头部插入 O(1)，这是 vector 做不到的（vector 头部插入
//    要搬动全部元素，O(n)）。list 没有 operator[]，访问第 k 个元素只能
//    advance 一步步走：advance 3 步后 *it = 3 印证"链表访问是 O(n)"。
//    splice 把 l2 的 {100,200} 整体搬到 l1 开头，l2 立即变空（size=0）——
//    节点被"搬"走而不是"拷"走，这就是 O(1) 的原因：只改几个指针。
//    merge 把两个已排序的 {1,3,5} 和 {2,4,6} 归并成有序的 {1,2,3,4,5,6}，
//    同样只搬节点不拷贝数据。sort+unique+remove 三步：先排序让相同值相邻，
//    unique 删相邻重复，remove 按值删除，最终剩 {1,3}（1 虽然出现过两次，
//    但 unique 只处理相邻重复，所以先 sort 是必须的）。
// 2. map 陷阱（本章最重要的实战点）：score 里只有 3 个键时，读
//    score["David"] 返回 0 并把 map 撑到 4 个元素——operator[] 在键不存在时
//    会"默认构造值并插入"，一次只读操作悄悄变成了写操作。这在配置读取、
//    词频统计里会造成"凭空多出键"的诡异 bug。正确姿势：find() 返回
//    end() 表示不存在，count() 返回 0/1（键唯一），二者都不插入。
//    map 迭代输出 Alice=90 Bob=85 Carol=88 David=0，按键字典序升序——
//    这是红黑树中序遍历的结果，map 自带"有序"属性。
// 3. set：8 个输入 {5,3,8,3,1,5,8,7} 去重后剩 5 个 {1,3,5,7,8}，重复值
//    静默丢弃，且自动升序。set.find(7) 打印 1（true）——存在性查询 O(log n)。
// 4. 复杂度总表（真实行业数据）：这是 STL 选型的核心依据。vector 尾插均摊
//    O(1) 是因为"偶尔扩容搬全部元素，摊到每次是常数"；list 中部插入 O(1)
//    但随机访问 O(n)——所以"频繁中部插入"选 list，"频繁按下标访问"选
//    vector；map/set 所有操作 O(log n) 稳定且有序；unordered_map 均摊 O(1)
//    但无序且哈希开销大（元素少时反而不如 map）。
// ============================================================================
