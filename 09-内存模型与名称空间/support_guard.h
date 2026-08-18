// ============================================================================
// 文件名 : support_guard.h —— 02_名称空间与链接性.cpp 的配套头文件
// 用途   : 演示头文件守卫方式②：#ifndef 宏守卫（传统标准做法）
// 原理   : 第一次包含时 GUARD 宏未定义 → 定义它并展开全部内容；
//          第二次包含时 GUARD 宏已定义 → 整个文件被 #ifndef 拦下，什么都不展开。
// 优点   : 纯标准 C++，任何编译器都支持；即使同一文件被复制多份也各自守卫。
// 缺点   : 宏名必须全局唯一——两个不相干的头文件若都写 #ifndef HEADER_H_
//          （宏名撞车），后包含的那个会被错误地整个跳过（内容丢失）。
//          所以工程规范要求宏名带上项目前缀+完整路径，如 CH09_SUPPORT_GUARD_H_。
// 对比   : #pragma once 无宏名冲突问题，但依赖文件路径身份（详见 support_shared.h）。
// ============================================================================
#ifndef CH09_SUPPORT_GUARD_H_
#define CH09_SUPPORT_GUARD_H_

namespace guarded {

    // 与 support_shared.h 同理：C++17 内联变量，可在头文件中安全定义。
    inline int magic = 42;

    inline int triple(int x) { return x * 3; }

}  // namespace guarded

#endif  // CH09_SUPPORT_GUARD_H_
