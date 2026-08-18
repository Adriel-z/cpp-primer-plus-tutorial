// ============================================================================
// 文件名 : support_shared.h —— 02_名称空间与链接性.cpp 的配套头文件
// 用途   : 演示头文件守卫方式①：#pragma once
// 背景   : 头文件会被多个 .cpp include，甚至同一个 .cpp 可能间接包含多次；
//          若无守卫，同一份声明被展开多遍 → "redefinition" 编译错误（见 README 真实报错）。
// 守卫方式①：#pragma once —— 编译器看到第二次 include 同一个文件时直接跳过。
//   * 优点：写法一行、无宏名冲突风险、编译略快（不重新打开文件）
//   * 缺点：非 C++ 标准（但 MSVC / GCC / Clang 全支持，事实标准）；
//           依赖"文件路径身份"，同一文件经不同路径/符号链接包含时可能失效
//   * 现状：Google C++ Style Guide 现推荐 #pragma once；
//           LLVM / Chromium 等超大项目因兼容老工具链仍大量使用 #ifndef 守卫
// ============================================================================
#pragma once

// 名称空间 shared：头文件里定义的"共享设施"，供所有包含它的 .cpp 使用。
namespace shared {

    // C++17 内联变量（inline variable）：允许在头文件中"定义"变量，
    // 所有翻译单元共享同一个对象（链接器把它们合并成一份）。
    // C++17 之前头文件里定义变量会触发 ODR 违反（multiple definition），
    // 只能用"声明 + 某个 .cpp 里定义"的绕法；C++17 起可以直接写。
    inline int version = 9;

    // 内联函数：自 C++98 起就允许在头文件中定义（多次相同定义不违反 ODR）。
    inline int add(int a, int b) { return a + b; }

    // constexpr 变量隐式具备内联属性；又因为 const 使命名空间作用域的变量
    // 默认拥有【内部链接】（除非显式 extern），所以每个 TU 各有一份拷贝，
    // 对常量来说无所谓——它们只是"值"，没有身份。
    constexpr double PI = 3.14159265358979323846;

}  // namespace shared
