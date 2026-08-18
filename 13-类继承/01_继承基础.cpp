/*
 * ============================================================
 * 01_继承基础.cpp —— 继承：从"学生是一种人"开始
 * ------------------------------------------------------------
 * 对应知识点：《C++ Primer Plus（第6版）》第 13 章《类继承》—— 继承基础
 * 学习目标：
 *   1. 掌握派生类定义语法：class Derived : public Base
 *   2. 牢记三种继承方式（public/protected/private）对成员访问级别的影响表
 *   3. 掌握构造/析构顺序：基类先构造、派生类后构造；析构顺序恰好相反
 *   4. 理解派生类不能直接访问基类 private 成员（只能走 protected 或公有接口）
 *   5. 建立 is-a（"是一种"）关系直觉：学生是一种人
 * 编译运行：
 *   g++ -std=c++17 -Wall -Wextra -pedantic 01_继承基础.cpp -o /tmp/01_继承基础.bin
 *   /tmp/01_继承基础.bin
 * ------------------------------------------------------------
 * 三种继承方式对"基类成员在派生类中的访问级别"的影响表（面试必考）：
 *   ┌────────────────┬────────────────┬───────────────────┬─────────────────────┐
 *   │ 继承方式        │ 基类 public    │ 基类 protected    │ 基类 private        │
 *   ├────────────────┼────────────────┼───────────────────┼─────────────────────┤
 *   │ public 继承     │ public         │ protected         │ 不可直接访问        │
 *   │ protected 继承  │ protected      │ protected         │ 不可直接访问        │
 *   │ private 继承    │ private        │ private           │ 不可直接访问        │
 *   └────────────────┴────────────────┴───────────────────┴─────────────────────┘
 *   规律：① 基类 private 成员在任何继承方式下都不可被派生类直接访问
 *           （它确实存在于派生类对象的内存里，但只能通过基类的公有/保护接口间接使用）；
 *         ② 继承方式只决定"基类 public / protected 成员"降级成什么：
 *           public 继承 → 级别不变；protected 继承 → 一律变 protected；
 *           private 继承 → 一律变 private（第 14 章《代码重用》再展开）。
 * ============================================================
 */
#include <iostream>
#include <string>

// =====================================================================
// 1. 基类 Person（人）：把"所有人的共性"（属性 + 行为）抽象出来
// =====================================================================
class Person {
public:
    // 构造函数：姓名由外部传入；年龄、身份证号一并初始化
    Person(const std::string& name, int age, const std::string& id)
        : m_age(age), m_name(name), m_id(id) {   // 初始化顺序必须与成员声明顺序一致（见类体声明次序），否则 -Wreorder 警告
        std::cout << "  [Person 构造] " << m_name << " 出生了\n";
    }

    // 虚析构函数：为什么是 virtual？02 例程专门演示（基类指针 delete 派生类对象）
    virtual ~Person() {
        std::cout << "  [Person 析构] " << m_name << " 离开了\n";
    }

    // 公有接口：任何人都有"自我介绍"的能力
    void introduce() const {
        // 这里能直接读 m_name / m_id，因为它们是 Person 自己的 private 成员
        std::cout << "  我叫 " << m_name << "，今年 " << m_age
                  << " 岁，身份证号 " << m_id << "。\n";
    }

    // 公有 getter：外部代码通过接口读取年龄（读私有数据必须走接口）
    int getAge() const { return m_age; }

protected:
    // protected 成员：Person 自己和派生类（Student）能访问，外部不能
    // 为什么需要 protected？—— 因为 Student::study() 里要读年龄，见下
    int m_age;

private:
    // private 成员：只有 Person 自己（及友元）能碰
    // 身份证号是最敏感的数据：连派生类都不能直接读，只能走公有接口 introduce()
    std::string m_name;
    std::string m_id;
};

// =====================================================================
// 2. 派生类 Student（学生）：is-a —— "学生是一种人"
// =====================================================================
class Student : public Person {            // 语法：class 派生类 : 继承方式 基类
public:
    // 派生类构造函数：先构造基类部分，再构造自己的部分
    // 冒号后 Person(...) 叫"基类初始化列表"：基类必须在这里显式初始化
    Student(const std::string& name, int age, const std::string& id, int grade)
        : Person(name, age, id), m_grade(grade) {
        std::cout << "  [Student 构造] 学生入学（年级 " << grade << "）\n";
    }

    // 派生类析构：打印日志用。注意顺序 —— 先析构派生类自己的部分，再析构基类部分
    ~Student() override {
        std::cout << "  [Student 析构] 学生离校\n";
    }

    // 派生类新增行为：只有学生才有的"学习"
    void study() const {
        // 直接读 m_age 为什么合法？因为 m_age 在基类里声明为 protected：
        // 派生类是"家族成员"，有权访问家族的受保护财产
        std::cout << "  （学生，年龄 " << m_age << " 岁，正在学习……）\n";
    }

    // 重写（覆盖）基类的公有接口，输出学生身份
    void introduce() const {
        // m_name 是基类 private —— 派生类无权直接读！
        // 取消下面这行注释会编译报错（真实报错信息见文件末尾"编译期错误演示"）：
        // std::cout << m_name;
        // 正确做法：显式调用基类版本，让基类自己读自己的私有数据
        Person::introduce();               // "类名::函数名"显式调用基类版本
        std::cout << "  我是一名学生，就读初中 " << m_grade << " 年级。\n";
    }

private:
    int m_grade;                           // 派生类自己的新数据成员
};

int main() {
    std::cout << "========== 演示 1：is-a 关系与向上转型 ==========\n";
    Student s("张伟", 14, "110101201001012345", 3);
    s.introduce();                         // 调用派生类重写后的版本（比基类多一行）
    s.study();                             // 派生类新增方法，基类 Person 没有

    // 公有继承下，派生类对象"是一种"基类对象：
    // Student* 可以隐式转换成 Person*（向上转型，编译期完成，永远安全）
    Person* p = &s;
    std::cout << "  Person* p = &s 之后，p->getAge() = "
              << p->getAge() << "（通过基类公有接口读取）\n";

    // 但指针的静态类型是 Person*，"看不到" Student 新增的 study()：
    // p->study();   // ❌ 编译错误：'class Person' has no member named 'study'
    // 反过来 Student* 也不能转成其他不相干类型 —— 类型安全由编译器保证

    std::cout << "\n========== 演示 2：访问级别三连问 ==========\n";
    std::cout << "  ① 基类 public 成员：外部代码可访问 —— s.getAge() = "
              << s.getAge() << "\n";
    // ② 基类 protected 成员：派生类可访问（study() 里用了 m_age），
    //    但外部代码不可访问（取消注释即报错，见末尾编译期错误演示）：
    // std::cout << s.m_age;
    // ③ 基类 private 成员：派生类也不可访问（introduce() 里已演示），
    //    只能通过基类公有接口间接使用

    std::cout << "\n========== 演示 3：构造与析构顺序 ==========\n";
    std::cout << "  --- 进入内层作用域，创建第二个学生 ---\n";
    {
        Student t("李华", 13, "110101201101011234", 2);
        std::cout << "  （李华在校期间……）\n";
    }   // ← 离开作用域，t 被销毁：派生类先析构、基类后析构
    std::cout << "  --- 已离开内层作用域 ---\n";

    std::cout << "\n========== 演示 4：对象的内存布局（基类部分 + 派生类部分） ==========\n";
    // sizeof 验证：派生类对象 = 基类部分 + 自己的数据成员（含对齐填充）
    // Person 含 2 个 std::string + 1 个 int + 1 个虚表指针 vptr；
    // std::string 在 libstdc++（GCC 的 C++ 标准库）中占 32 字节（SSO 小字符串优化）
    // 本机实测：Person=80（8 vptr + 32+32 string + 4 int + 4 对齐），
    //           Student=88（80 + 4 m_grade + 4 对齐），差 8 字节 —— 见文件末尾运行输出
    std::cout << "  sizeof(Person)  = " << sizeof(Person)  << " 字节\n";
    std::cout << "  sizeof(Student) = " << sizeof(Student) << " 字节\n";
    std::cout << "  差 = " << sizeof(Student) - sizeof(Person)
              << " 字节（Student 新增的 m_grade + 对齐填充）\n";

    std::cout << "\n程序正常结束。\n";
    // main 结束，s 离开作用域被销毁 —— 观察输出的最后两行：先 [Student 析构] 后 [Person 析构]
    return 0;
}

/* ===== 运行结果与解析 ===== */
/* 编译命令：
   g++ -std=c++17 -Wall -Wextra -pedantic 01_继承基础.cpp -o /tmp/01_继承基础.bin
   （本机实测：g++ 15.2.0 / Ubuntu 26.04 / x86-64，零警告零错误通过）

   运行输出（本机实测：g++ 15.2.0 / Ubuntu 26.04 / x86-64）：
   ========== 演示 1：is-a 关系与向上转型 ==========
     [Person 构造] 张伟 出生了
     [Student 构造] 学生入学（年级 3）
     我叫 张伟，今年 14 岁，身份证号 110101201001012345。
     我是一名学生，就读初中 3 年级。
     （学生，年龄 14 岁，正在学习……）
     Person* p = &s 之后，p->getAge() = 14（通过基类公有接口读取）

   ========== 演示 2：访问级别三连问 ==========
     ① 基类 public 成员：外部代码可访问 —— s.getAge() = 14

   ========== 演示 3：构造与析构顺序 ==========
     --- 进入内层作用域，创建第二个学生 ---
     [Person 构造] 李华 出生了
     [Student 构造] 学生入学（年级 2）
     （李华在校期间……）
     [Student 析构] 学生离校
     [Person 析构] 李华 离开了
     --- 已离开内层作用域 ---

   ========== 演示 4：对象的内存布局（基类部分 + 派生类部分） ==========
     sizeof(Person)  = 80 字节
     sizeof(Student) = 88 字节
     差 = 8 字节（Student 新增的 m_grade + 对齐填充）

   程序正常结束。
     [Student 析构] 学生离校
     [Person 析构] 张伟 离开了

   逐行解析（结合知识点）：
   - 演示 1 前两行：创建 Student 时，先打印 "[Person 构造]"，后打印 "[Student 构造]"。
     这是 C++ 的硬性规定：派生类对象 = 基类部分 + 派生类部分，必须先"建成"基类部分。
     如果基类构造函数不先跑完，派生类构造函数体里访问基类成员（如 study() 里的 m_age）
     时它还不存在 —— 所以基类构造函数必须在初始化列表（Person(...)）里先于派生类执行。
   - "我叫 张伟，…… 身份证号 110101201001012345。"：这一行是 Person::introduce() 输出的。
     Student::introduce() 里用 Person::introduce() 显式调用基类版本 —— 重写不是替换而是
     "扩展"：先让基类完成自我介绍，再补一句学生身份。身份证号 18 位编码是真实国家标准
     GB 11643-1999：6 位行政区划码（110101=北京市东城区）+ 8 位出生日期（20100101）
     + 3 位顺序码 + 1 位校验码。
   - "（学生，年龄 14 岁，正在学习……）"：study() 是派生类新增方法，内部直接用了 m_age。
     m_age 是 protected —— 验证"派生类可访问基类 protected 成员"。同时它读到的 14 与
     introduce() 里的 14 一致，说明基类部分和派生类部分共享同一份 m_age（同一对象）。
   - "Person* p = &s 之后，p->getAge() = 14"：Student* 隐式转 Person*（向上转型），
     通过基类公有接口读取私有数据 —— 这是"学生是一种人"在代码层面的直接体现：
     凡是能接受 Person 的地方都能接受 Student。
   - 演示 2 第 ① 行：基类 public 成员在派生类对象上可直接访问（继承后仍是 public）。
     ②（protected）和 ③（private）是"编译期错误演示"，见本文件末尾编译期错误演示块。
   - 演示 3 的内层作用域：构造日志是 [Person 构造] → [Student 构造]（基类先、派生类后）；
     离开作用域时的析构日志是 [Student 析构] → [Person 析构]，与构造严格相反。
     原因：析构要"倒着拆楼" —— 派生类成员可能依赖基类部分（比如派生类的资源释放
     要用基类提供的接口），所以先销毁派生类自己的部分，最后销毁基类部分。
   - 演示 4：sizeof(Person)=80 = 8（vptr 虚表指针，因 Person 有虚函数）+ 32（m_name，
     libstdc++ 的 std::string 占 32 字节，SSO 小字符串优化实现）+ 4（m_age）
     + 32（m_id）= 76，按 8 字节对齐 → 80。sizeof(Student)=88 = 80 + 4（m_grade）→ 对齐 88。
     差 8 字节 = m_grade 的 4 字节 + 4 字节对齐填充。这印证了两件事：
     ① 派生类对象的内存里"装着"完整的基类部分；
     ② 有虚函数的类每个对象多 8 字节（vptr）—— 这就是 02 例程虚表机制的伏笔。
   - 最后两行：main 结束时 s 离开作用域被销毁，析构顺序同样是先 [Student 析构]
     后 [Person 析构]，与内层作用域的 t 完全一致 —— 顺序规律与对象在哪个作用域无关。
   - 全程零警告零错误：唯一踩过的坑是成员初始化列表顺序（m_name 先于 m_age 写会触发
     -Wreorder 警告），已按"初始化顺序必须与成员声明顺序一致"修正 —— 这是工程上常见的
     -Wreorder 陷阱，编译器默认开启。
   */

/* ===== 编译期错误演示（本机真实 g++ 15.2 报错）===== */
/* ① 派生类访问基类 private 成员：
     源码：class P { private: int x; };
           class D : public P { void f() { x = 1; } };
     报错：
       e1_private.cpp: In member function ‘void D::f()’:
       e1_private.cpp:2:33: error: ‘int P::x’ is private within this context
           2 | class D : public P { void f() { x = 1; } };
             |                                 ^
       e1_private.cpp:1:24: note: declared private here
           1 | class P { private: int x; };
             |                        ^
     解读："is private within this context" + "declared private here" —— 编译器明确
     指出该成员是 private，且声明位置在基类中。private 的语义就是"只有本类（及友元）
     可见"，派生类不属于"本类"，所以直接访问必然编译失败；正确做法是走基类公有接口
     （本例程 introduce()/getAge() 的做法）或把成员改为 protected。
   ② 外部代码访问 protected 成员：
     源码：class P { protected: int x; };
           int main() { P p; p.x = 1; }
     报错：
       e1_protected.cpp: In function ‘int main()’:
       e1_protected.cpp:2:21: error: ‘int P::x’ is protected within this context
           2 | int main() { P p; p.x = 1; }
             |                     ^
       e1_protected.cpp:1:26: note: declared protected here
     解读：protected 只对"本类 + 派生类"可见，main() 里的 p 是外部代码，
     无权访问 —— 派生类里能用的成员，外部照样不能用，这就是访问级别的分层。
*/
