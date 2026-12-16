
OUTPUT_FORMAT(elf32-i386)       # 指定输出 ELF 的格式, 32-bit, 小段, Intel 386 架构
OUTPUT_ARCH(i386)               # 指定目标架构是 i386
ENTRY(_start)                   # 指定入口符号

# 链接脚本:
# 描述输入文件中的各个 section, 最终被放到输出文件/内存布局的什么位置
# 当前这个项目没有使用 MEMORY {} 不是因为它不需要内存布局, 而是因为:
# QEMU 直接根据 ELF 的 Program Header 加载内核, 不需要像裸机 Flash 编程那样把每个 section 绑定到某块固定的 SoC Flash/RAM 区域

MEMORY
{
    # USELESS (rx) : ORIGIN = 0x00000000, LENGTH = 1M
}

# SECTION 是 GNU ld 链接脚本的核心部分, 可以理解为: 
# 在这里定义输出文件中有哪些输出 section, 以及每个输出 section 怎样由输入 section 组合而成, 放在什么地址

SECTIONS
{
    # 这里的 . 是GNU ld 的当前地址计数器, 通常对应当前输出位置的虚拟内存地址 VMA
    # 从地址 0x100000 开始布置后面的输出 section
    # 是不是在 ELF 文件开头跳过 1 MiB
    # 不是, 这是最容易误解的地方
    # . = 1M 设置的是:
    # section 的加载/运行地址
    # 不是: section 在 ELF 文件中的文件偏移
    #
    # ELF 文件概念上同时有两种地址:
    # 文件偏移 File Offset	    数据在 ELF 文件中从第几个字节开始
    # 虚拟地址 VMA	            加载后 section 在内存中的地址
    # 物理地址 LMA	            数据实际加载到物理内存的地址
    #
    # ELF 文件开头仍然大致是:
    # ELF Header
    # Program Header Table
    # ...
    #
    # 并不会真的在文件里塞入 1 MiB 的零
    # 加载器读取 Program Header 后, 知道
    #
    # 把文件偏移 0x???? 的数据
    # 加载到物理地址 0x100000
    #
    # 概念上类似:
    # p_offset = 某个文件偏移
    # p_vaddr  = 0x100000
    # p_paddr  = 0x100000
    #
    # 所以. = 1M 是"把东西放到内存的 1 MiB 地址", 不是在文件前挖一个 1 MiB 空洞
    # 只有某些裸二进制 .bin 输出, 才可能真的出现前置填充


    . = 1M; # 内核从 1 MiB 物理地址开始布局, 这是 x86 传统内核常用的加载区域


    # 定义一个名为 .multiboot 的输出 section
    # 收集所有输入文件中的 .multiboot section, 并且保留它
    .multiboot : {
        KEEP(*(.multiboot))
    }

    # 创建一个名为 .text 的输出 section, 把所有输入文件中的 .text* 类 section 放进去
    # 第一个 * 表示匹配输入的文件名称
    # 第二个 * 表示匹配输入的section名称
    # 遍历所有参与链接的输入文件, 收集其中名字匹配 .text* 的输入 section
    # 可以写成类似于 boot.o(.text._start) 这种
    .text : {
        *(.text*)
    }

    # 两个 rodata 名字一样:
    # 外面的是 "链接器生成的输出 section"
    # 里面的是 "编译/汇编产生的输入 section 名称模式"
    .rodata : {
        *(.rodata*)
        # *(.rodata .rodata.*)
    }

    # 通常存放初始值非零的全局/静态变量
    .data : {
        *(.data*)
    }

    # NOLOAD 不为初始为零的数据在文件中浪费空间
    # 和普通 section 的区别
    # 普通 .data:
    # - 文件中保存实际初始值
    # - 加载时把这些字节写入内存
    #
    # .bss (NOLOAD):
    # - 文件中不保存实际字节
    # - 只记录它有多大
    # - 加载器为它预留内存, 并通常将这部分初始化为 0
    # 例如 char buffer[16384];
    # ELF 不需要在文件里真的存 16384 个零, 只需要记录:
    # .bss 大小 = 16384
    # 所以 NOLOAD 的意思不是"不加载到内存", 而是:
    # 不把 section 内容作为文件字节加载, 运行时它仍然占内存

    .bss (NOLOAD) : {
        *(.bss*)
        *(COMMON)

        # 什么是 common 符号
        # 在 C 语言中，未初始化的全局变量 (如 int x;)
        # 在传统编译模型下会被放入一个叫 COMMON 的特殊"输入段"
        # 它不是一个真正的段, 而是链接器眼中的一种占位符, 表示"这里有个未初始化变量, 最终大小和地址由链接器决定"
        # int global_counter;
        # 在不同编译模式下, 它可能进入 .bss 或 COMMON
    }

    # 其他一些常见属性:

    # 0.只记录大小
    # .bss (NOLOAD) : {
    # }

    # 1.可以指定放到 MEMORY 中
    # .test : {
    # } > USELESS

    # 2.可以指定 AT 某个地址
    # .data : AT(0x08020000) {
    # }

    # 3.可以指定字节对齐:
    # .data ALIGN(16) : {
    # }

    # 4.可以标记 section 只读 (最终 ELF Program Header 的权限还会受到链接器如何合并 section 成 segment 的影响):
    # .rodata : {
    # } READONLY

    # 5.和 alignment 有关, 用于控制输出 section 对齐:
    # .text BLOCK(4K) : {
    # }

    # 6.控制输入 section 放入输出 section 时的子对齐:
    # .text : SUBALIGN(4) {
    # }

    # 7.影响 common symbol 的分配
    # .bss : FORCE_COMMON_ALLOCATION {
    # }
    # 这个命令解决什么问题
    # 默认情况下, 链接器只在生成最终可执行文件时, 才会为这些 common 符号分配实际地址 (通常归入 .bss)
    # 如果用 ld -r 做部分链接 (把多个 .o 合并成一个更大的 .o, 但还不生成最终可执行文件)
    # 链接器通常会跳过为 common 符号分配地址这一步, 把它们原样保留给后续的最终链接去处理
    #
    # FORCE_COMMON_ALLOCATION 就是用来打破这个默认规则的它等价于命令行选项 -d
    # 作用是: 即使当前输出是可重定位文件 (-r), 也强制链接器现在就给 common 符号分配空间


    # DSECT
    # COPY
    # INFO
    # OVERLAY
    # SORT(...)
    # NOCROSSREFS...






    # /DISCARD/ 包括前后的 / 是一个整体的标记, 固定的写法
    /DISCARD/ : {
        *(.comment*)            # .comment 汇编器/编译器经常写入:
                                # - 编译器版本
                                # - GCC 版本
                                # - assembler 版本

        *(.note*)               # .note*
                                # 工具链可能生成各种 ELF Note, 例如:
                                # - GNU build-id
                                # - ABI 信息
                                # - 架构信息
                                # - 某些安全特性说明

                                # 链接参数已经有 --build-id=none 时可能不会生产这些信息, 但是可以覆盖其他 note

        *(.eh_frame*)           # .eh_frame
                                # EH 是 Exception Handling, 帧是 Frame
                                # .eh_frame 通常用于:
                                # - C++ 异常展开
                                # - 栈展开
                                # - 调试器/性能工具分析调用

                                # 当前内核是 freestanding, 而且禁用了
                                # -fno-asynchronous-unwind-tables
                                # -fno-unwind-tables
                                # 所以可能没有太多相关内容, 但脚本仍然可以统一丢弃

    }
}

# 当前脚本生成的内存布局大致是什么样? 概念上类似:
#
# 高地址
# ┌─────────────────────────────┐
# │ .bss                        │
# │ 栈、零初始化变量             │
# ├─────────────────────────────┤
# │ .data                       │
# │ 初始值非零变量               │
# ├─────────────────────────────┤
# │ .rodata                     │
# │ 字符串等只读数据             │
# ├─────────────────────────────┤
# │ .text                       │
# │ _start、kernel_main 等代码   │
# ├─────────────────────────────┤
# │ .multiboot                  │
# │ Multiboot 1 加载头           │
# └─────────────────────────────┘
# 0x100000
#
# 实际地址之间可能有对齐填充, 不会严格一个挨一个
# ELF 文件则概念上更像:
#
# ELF Header
# Program Header Table
# .multiboot 数据
# .text 数据
# .rodata 数据
# .data 数据
# .bss 不占文件字节, 只记录大小
# 加载后, .bss 对应的内存区域由加载器准备










# section 和 segment 还要再区分一次
# GNU ld 脚本里写的是 section
# 但 ELF 加载器主要读取的是 segment
# ELF Program Header 描述的是:
# PT_LOAD segment
#
# 一个 segment 可能包含多个 section
# 当前脚本把:
# .multiboot
# .text
# .rodata
# .data
# .bss
# 依次放置, 链接器可能把它们合并进同一个可加载段, 因此出现:
# LOAD segment with RWX permissions
#
# 也就是说:
# 链接脚本中的 section 顺序, 不等于最终一定一个 section 对应一个 segment
# 后续可以通过对齐, 段属性, PHDRS 等方式, 拆成:
#
# 只读代码段
# 只读数据段
# 可写数据段
