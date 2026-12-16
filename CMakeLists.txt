
# @file:       CMakeLists.txt
# @author:     WubinWang
# @contact:    wubinstu@163.com
# @date:       2026-01-01
# @license:    MIT License
#
# Copyright (c) 2026 WubinWang
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
#
# DISCLAIMER:
# 1. User acknowledges all application risks and consequences arising from usage
#    of this software are exclusively borne by the user.
# 2. The original author shall not be held liable for any direct, indirect,
#    incidental, special, exemplary or consequential damages.
# 3. No warranty of fitness for particular purpose or non-infringement is provided.


cmake_minimum_required(VERSION 3.13...3.27)

project(fos
        DESCRIPTION ""
        VERSION 1.0.1
        LANGUAGES ASM C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_STANDARD 23)
set(CMAKE_CXX_STANDARD 23)

enable_testing()

# 这个自定义 target 不做任何事, 只用于 cmake tool 插件 "编译目标" 的占位符
add_custom_target(cmake-build-none COMMAND true)

add_subdirectory(test)

add_executable(${PROJECT_NAME}
    ${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/boot.S
    ${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/main.c
)

set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX .elf)

target_compile_options(${PROJECT_NAME} PRIVATE
    -m32                                                # 生成 32-bit i386 代码
    -ffreestanding                                      # 这个选项告诉编译器, 代码将运行在一个可能没有标准库, 且程序入口不一定是 main 的环境中
                                                        # 核心影响: 它会隐式启用 -fno-builtin 即编译器不再假设 strlen, printf 等标准函数的行为, 也不会将它们替换为内置的高效实现
                                                        # 这在你编写操作系统内核, 引导程序或嵌入式固件时非常关键, 因为这些环境通常没有完整的 C 库支持

    -fno-pie                                            # 生成非位置无关代码 (no-position-independent-executable, 对立于 pie)
                                                        # 并使用固定链接地址, 让编译器生成传统的, 固定地址加载的代码
                                                        # 通常用于需要固定内存布局的场景 (如某些内核模块, 嵌入式裸机程序) 或为了排查兼容性问题

    -fno-stack-protector                                # 现代编译器 (如 GCC) 默认会为函数插入一种叫"栈金丝雀"(Stack Canary)的保护
                                                        # 它会在栈上的局部变量与返回地址之间放一个随机值, 函数返回前检查该值是否被改动:
                                                        # 若被改动 (通常意味着发生了栈溢出攻击) 程序会立即终止
                                                        # -fno-stack-protector 就是告诉编译器不要生成这些检查代码

    -fno-asynchronous-unwind-tables                     # 关闭生成异步栈展开表, 这种表在每条指令的边界都是精确的
                                                        # 它的存在是为了让调试器, 性能分析器或垃圾回收器能在程序执行的任意时刻 (比如收到信号时) 中断程序并正确展开调用栈

    -fno-unwind-tables                                  # 关闭生成基本的栈展开表, 这个表只在函数调用点 (call site) 附近是准确的
                                                        # 通常用于支持语言层面的异常处理 (如 C++ 的 throw) 或基本的调用栈回溯\

                                                        # 在大多数现代 Linux 系统上, GCC 默认会生成异步展开表 (-fasynchronous-unwind-tables)
                                                        # 这主要是为了支持调试器和系统级的栈回溯
                                                        # -fno-unwind-tables 可以看作是一个更弱的请求, 如果异步表被禁用了, 它可能还会尝试生成一个精度较低的表
                                                        # 而 -fno-asynchronous-unwind-tables 则明确要求不要生成那种高精度的表
    $<$<CONFIG:Debug>:-g>
    $<$<CONFIG:Debug>:-O0>
)

target_link_options(${PROJECT_NAME} PRIVATE
    -m32
    -nostdlib
    -no-pie
    -Wl,--build-id=none                                         # -Wl, 是 GCC 编译驱动程序的一个特殊前缀, 
                                                                # 它的作用是告诉 GCC: "逗号后面的这部分内容, 不要自己处理, 直接原样传给底层的链接器 (通常是 ld)""
                                                                # Build ID 是 GNU 链接器在生成 ELF 格式文件时, 默认嵌入的一个唯一标识符 (一串十六进制字符串) 通常存放在名为 .note.gnu.build-id 的 ELF 注释段中
                                                                # 它的主要设计目的是关联调试信息, 当你发布一个被 strip (剥离符号) 的程序时
                                                                # 如果后续需要调试或分析崩溃转储 (core dump) 系统可以通过这个 Build ID 去调试信息服务器 (如 debuginfod) 上自动找到对应的, 包含完整符号的原始文件
                                                                # 所以在裸机/内核中, 编译的是一个独立环境下的产物, 没有 Linux 用户态那套 debuginfod 或包管理器来管理调试符号, 这个 Build ID 在这里没有使用场景

    -Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/linker.ld
    -Wl,-e,_start
)

add_custom_target(qemu-run
    COMMAND
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/qemu_run.py"
        "$<TARGET_FILE:${PROJECT_NAME}>"
    DEPENDS ${PROJECT_NAME}
    USES_TERMINAL
)

add_custom_target(qemu-debug
    COMMAND
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/qemu_debug.py"
        "$<TARGET_FILE:${PROJECT_NAME}>"
    DEPENDS ${PROJECT_NAME}
    USES_TERMINAL
)



string(TIMESTAMP BUILD_TIMESTAMP "%Y-%m-%d %H:%M:%S")
message(STATUS "Build TimeStamp = ${BUILD_TIMESTAMP}")
message(STATUS "System Name = ${CMAKE_SYSTEM_NAME}")
message(STATUS "System Processor = ${CMAKE_SYSTEM_PROCESSOR}")
message(STATUS "C Compiler(F) = ${CMAKE_C_COMPILER}${CMAKE_C_FLAGS}")
message(STATUS "C++ Compiler(F) = ${CMAKE_CXX_COMPILER}${CMAKE_CXX_FLAGS}")
message(STATUS "Assembler = ${CMAKE_ASM_COMPILER}")
message(STATUS "Linker = ${CMAKE_LINKER}")
message(STATUS "Archiver = ${CMAKE_AR}")
message(STATUS "Make Program = ${CMAKE_MAKE_PROGRAM}")
message(STATUS "Project Name = ${CMAKE_PROJECT_NAME}")
message(STATUS "Project Version = ${CMAKE_PROJECT_VERSION}")
message(STATUS "Project Build Type = ${CMAKE_BUILD_TYPE}")
message(STATUS "Project Source Path = ${CMAKE_SOURCE_DIR}")
message(STATUS "C Language Standard = ${CMAKE_C_STANDARD}")
message(STATUS "CXX Language Standard = ${CMAKE_CXX_STANDARD}")
message(STATUS "Binary OutPut Path = ${PROJECT_BINARY_DIR}/${EXECUTABLE_OUTPUT_PATH}")
message(STATUS "Library Output Path = ${PROJECT_BINARY_DIR}/${LIBRARY_OUTPUT_PATH}")
message(STATUS "Install Path = ${CMAKE_INSTALL_PREFIX}")
