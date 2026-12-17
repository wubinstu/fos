# 第二阶段：启动约定与内存布局

> 前置条件：已完成 [第一阶段](01_first_kernel.md)，能从 `fos-engineered-chapter-01` 正常构建、运行和调试。
>
> 本阶段成果：让内核打印 Multiboot 启动信息、基本内存信息、各个 section 的地址范围和栈范围，并能用 `readelf`、`nm`、`objdump` 解释这些数字。
>
> 本章仍使用 QEMU 的 `-kernel` 直接加载 Multiboot ELF，不制作 ISO，也不提前引入 GRUB 磁盘启动。

## 0. 如何开始本章

先切换到第一阶段的工程化快照：

```bash
git checkout fos-engineered-chapter-01
```

确认可以构建和运行：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
python3 scripts/qemu_run.py build/fos.elf
```

预期仍能看到：

```text
FOS stage 1: fos kernel main start
FOS stage 1: halt
```

按 `Ctrl-C` 结束 QEMU。

本章的 raw 快照还没有创建。跟着本章完成代码后，再创建：

```text
fos-raw-doc-chapter-02
```

如果之后又加入工具链调整或练习，再创建：

```text
fos-engineered-chapter-02
```

## 1. 本章学什么

第一章已经让内核跑起来，但还留下几个问题：

1. QEMU 进入 `_start` 时，CPU 寄存器里有什么？
2. Multiboot 加载器把内存信息放在哪里？
3. `.text`、`.rodata`、`.data`、`.bss` 在内存里到底位于什么地址？
4. 栈从哪里开始，向哪个方向增长？
5. ELF 文件中的 section、program header 和内存中的布局是什么关系？

本章会把这些问题变成可以观察的输出。最终串口会打印类似下面的内容：

```text
FOS stage 2: Multiboot magic=0x2BADB002
FOS stage 2: info=0x00009500
FOS stage 2: memory lower=639 KiB, upper=129920 KiB
FOS stage 2: kernel=[0x00100000, 0x00104500)
FOS stage 2: multiboot=[0x00100000, 0x0010000C)
FOS stage 2: text=[0x0010000C, 0x001003D5)
FOS stage 2: rodata=[0x001003D8, 0x001004F3)
FOS stage 2: data=[0x001004F4, 0x001004FC)
FOS stage 2: bss=[0x00100500, 0x00104500)
FOS stage 2: stack=[0x00100500, 0x00104500)
```

具体地址会随着代码、编译器和链接布局变化，不需要和示例逐位相同。需要理解的是地址之间的关系和意义。

## 2. 先观察现有的 ELF

在修改代码之前，先学会看工具输出。

```bash
file build/fos.elf
grub-file --is-x86-multiboot build/fos.elf
readelf -hW build/fos.elf
readelf -SW build/fos.elf
readelf -lW build/fos.elf
nm -n build/fos.elf
objdump -d -Mintel build/fos.elf
```

这些工具分别回答不同问题：

| 工具 | 主要用途 |
|---|---|
| `file` | 快速确认 ELF 架构和格式 |
| `grub-file --is-x86-multiboot` | 检查 Multiboot 1 头是否有效 |
| `readelf -hW` | 查看 ELF header、入口地址和架构 |
| `readelf -SW` | 查看 section table |
| `readelf -lW` | 查看 program header 和 LOAD segment |
| `nm -n` | 按地址查看符号 |
| `objdump -d -Mintel` | 反汇编并查看实际指令 |

先重点看 `readelf -lW` 中的 LOAD segment。一个 LOAD segment 通常包含：

- `Offset`：数据在 ELF 文件中的文件偏移。
- `VirtAddr`：加载后的虚拟地址。
- `PhysAddr`：加载后的物理地址。
- `FileSiz`：需要从文件读取的字节数。
- `MemSiz`：加载后占用的内存字节数。

当前内核没有开启分页，所以虚拟地址和物理地址相同。`. = 1M` 设置的是内存布局地址，不是在 ELF 文件开头填充 1 MiB 的零。

还要区分两个容易混淆的概念：

- **section**：链接器组织代码和数据的逻辑单位，例如 `.text`、`.rodata`、`.data`、`.bss`。
- **segment**：加载器实际读取和映射的单元，由 program header 描述。

一个 segment 可以包含多个 section。当前简单链接脚本可能把代码和数据放进同一个 RWX LOAD segment，因此出现 `LOAD segment with RWX permissions` 警告。本章先接受这个警告，后续学习内存保护时再拆分段权限。

## 3. Multiboot 启动约定

第一章已经在 ELF 前部放了 Multiboot 1 头：

```asm
.long 0x1BADB002
.long 0x00000003
.long -(0x1BADB002 + 0x00000003)
```

这里有两个不同的魔数，必须分清：

| 魔数 | 出现位置 | 含义 |
|---|---|---|
| `0x1BADB002` | ELF 前面的 Multiboot header | 告诉加载器“这是一个 Multiboot 1 内核” |
| `0x2BADB002` | 进入 `_start` 时的 `EAX` | 告诉内核“加载器已经按 Multiboot 约定准备好环境” |

根据 Multiboot 1 约定，进入 `_start` 时：

- `EAX = 0x2BADB002`。
- `EBX = Multiboot information structure 的物理地址`。
- CPU 已经处于 32-bit 保护模式。
- 中断还没有由内核接管，所以入口要先执行 `cli`。

Multiboot information structure 的前几个字段是：

```c
struct multiboot_info {
    unsigned int flags;
    unsigned int mem_lower;
    unsigned int mem_upper;
    // ...
};
```

当 `flags` 的 bit 0 为 1 时，`mem_lower` 和 `mem_upper` 有效：

- `mem_lower`：640 KiB 以下的内存，单位 KiB。
- `mem_upper`：1 MiB 以上的内存，单位 KiB。

QEMU 默认内存大小不同，这两个值也会不同。本章只读取前三个字段，不需要一次性实现完整结构。

## 4. 在 `boot.S` 中保存启动信息

打开 `src/kernel/boot.S`。找到 `_start`，在修改栈和调用 C 代码之前保存 `EAX` 和 `EBX`：

```asm
_start:
    mov %eax, multiboot_magic
    mov %ebx, multiboot_info

    cli
    mov $kernel_stack_top, %esp
    and $-16, %esp
    call kernel_main
```

这两条指令必须尽量早执行。后面设置栈、调用函数都会使用寄存器；如果等到 `kernel_main` 才读取，原始启动信息可能已经被覆盖。

然后在文件末尾的 `.bss` 前面增加两个 `.data` 变量：

```asm
.section .data
.align 4

.global multiboot_magic
multiboot_magic:
    .long 0

.global multiboot_info
multiboot_info:
    .long 0
```

它们使用 `.data`，因为 ELF 中会实际保存这两个 4 字节变量。虽然初始值是 0，但这里重点不是“是否为零”，而是让 C 代码能够通过符号访问它们。

最后把栈的起点也导出为符号。将原来的 `.bss` 栈块改成：

```asm
.section .bss
.align 16

.global kernel_stack_bottom
kernel_stack_bottom:
    .skip 16384

.global kernel_stack_top
kernel_stack_top:
```

原来的 `kernel_stack_top` 已经存在，这里不要重复定义，只需要补上 `.global` 和 `kernel_stack_bottom`。

现在 C 代码可以访问四个地址符号：

```text
multiboot_magic
multiboot_info
kernel_stack_bottom
kernel_stack_top
```

## 5. 在链接脚本中导出 section 边界

链接器不仅决定代码放在哪里，还可以给地址起名字。打开 `src/kernel/linker.ld`，在现有结构中增加边界符号。

下面只展示与本章有关的核心结构，已有注释可以保留：

```ld
OUTPUT_FORMAT(elf32-i386)
OUTPUT_ARCH(i386)
ENTRY(_start)

SECTIONS
{
    . = 1M;
    __kernel_start = .;

    .multiboot : {
        __multiboot_start = .;
        KEEP(*(.multiboot))
        __multiboot_end = .;
    }

    .text : {
        __text_start = .;
        *(.text*)
        __text_end = .;
    }

    .rodata : {
        __rodata_start = .;
        *(.rodata*)
        __rodata_end = .;
    }

    .data : {
        __data_start = .;
        *(.data*)
        __data_end = .;
    }

    .bss (NOLOAD) : {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        __bss_end = .;
    }

    __kernel_end = .;

    /DISCARD/ : {
        *(.comment*)
        *(.note*)
        *(.eh_frame*)
    }
}
```

这些符号不是变量，不占额外存储空间。它们只是“给某个地址起名字”：

```text
__text_start = .text 的起始地址
__text_end   = .text 的结束地址
```

符号定义在 section 内部，可以准确表示该 section 的边界。`__kernel_start` 和 `__kernel_end` 则表示整个内核映像占用的内存范围。

注意：`.bss` 使用 `NOLOAD`，不会在 ELF 文件中保存 16 KiB 的零，但加载后仍会占用内存。因此 `__bss_end - __bss_start` 表示运行时内存大小，不是文件大小。

## 6. 在 `main.c` 中读取并打印布局

打开 `src/kernel/main.c`。保留前面的串口函数，在 `serial_write` 后面增加本章代码。

### 6.1 类型、结构和外部符号

```c
typedef unsigned int u32;

#define MULTIBOOT_BOOT_MAGIC 0x2BADB002u

struct multiboot_info_t {
    u32 flags;
    u32 mem_lower;
    u32 mem_upper;
} __attribute__((packed));

extern u32 multiboot_magic;
extern u32 multiboot_info;

extern char kernel_stack_bottom[], kernel_stack_top[];
extern char __kernel_start[], __kernel_end[];
extern char __multiboot_start[], __multiboot_end[];
extern char __text_start[], __text_end[];
extern char __rodata_start[], __rodata_end[];
extern char __data_start[], __data_end[];
extern char __bss_start[], __bss_end[];
```

说明：

- 当前目标是 32-bit i386，所以 `unsigned int` 是 32 位，适合表示地址和魔数。
- `multiboot_info_t` 只定义结构开头的三个字段；访问这些字段不需要定义后面所有字段。
- `extern char __text_start[]` 表示“有一个外部地址符号”，不是普通字符数组。
- 在本章未开启分页的环境中，可以把 32-bit 地址符号转换成 `u32` 打印。

### 6.2 自己实现十六进制和十进制输出

内核没有 `printf`，先增加两个很小的转换函数：

```c
static void serial_write_hex(u32 value)
{
    char buffer[11];
    buffer[0] = '0';
    buffer[1] = 'x';

    for (int i = 0; i < 8; ++i) {
        u32 digit = (value >> ((7 - i) * 4)) & 0xF;
        buffer[2 + i] = digit < 10
            ? (char)('0' + digit)
            : (char)('A' + digit - 10);
    }

    buffer[10] = '\0';
    serial_write(buffer);
}

static void serial_write_dec(u32 value)
{
    char buffer[11];
    int position = 10;
    buffer[10] = '\0';

    do {
        buffer[--position] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);

    serial_write(&buffer[position]);
}
```

`serial_write_hex` 固定输出 8 位十六进制，例如 `0x00100000`，方便比较地址。`serial_write_dec` 用来打印 KiB 数值。

### 6.3 打印一个地址范围

```c
static void print_range(const char *name, char *start, char *end)
{
    serial_write(name);
    serial_write("=[");
    serial_write_hex((u32)start);
    serial_write(", ");
    serial_write_hex((u32)end);
    serial_write(")\n");
}
```

这里使用左闭右开区间：

```text
[start, end)
```

因此 `end` 指向范围后面的第一个地址，不属于该 section。section 大小就是：

```c
(u32)end - (u32)start
```

### 6.4 替换 `kernel_main`

把原来的 `kernel_main` 替换为：

```c
void kernel_main(void)
{
    serial_init();

    if (multiboot_magic != MULTIBOOT_BOOT_MAGIC) {
        serial_write("FOS stage 2: invalid Multiboot magic\n");
        for (;;) {
            __asm__ volatile("hlt");
        }
    }

    struct multiboot_info_t *info =
        (struct multiboot_info_t *)multiboot_info;

    serial_write("FOS stage 2: Multiboot magic=");
    serial_write_hex(multiboot_magic);
    serial_write("\nFOS stage 2: info=");
    serial_write_hex(multiboot_info);
    serial_write("\n");

    if ((info->flags & 1) != 0) {
        serial_write("FOS stage 2: memory lower=");
        serial_write_dec(info->mem_lower);
        serial_write(" KiB, upper=");
        serial_write_dec(info->mem_upper);
        serial_write(" KiB\n");
    }

    print_range("FOS stage 2: kernel", __kernel_start, __kernel_end);
    print_range("FOS stage 2: multiboot", __multiboot_start, __multiboot_end);
    print_range("FOS stage 2: text", __text_start, __text_end);
    print_range("FOS stage 2: rodata", __rodata_start, __rodata_end);
    print_range("FOS stage 2: data", __data_start, __data_end);
    print_range("FOS stage 2: bss", __bss_start, __bss_end);
    print_range("FOS stage 2: stack", kernel_stack_bottom, kernel_stack_top);

    for (;;) {
        __asm__ volatile("hlt");
    }
}
```

先检查 `EAX` 中的启动信息魔数，再通过 `EBX` 保存的地址读取内存信息。若魔数不正确，就输出错误并停机，避免继续解引用无效指针。

## 7. 重新构建并运行

在仓库根目录执行：

```bash
cmake --build build
python3 scripts/qemu_run.py build/fos.elf
```

预期看到类似输出：

```text
FOS stage 2: Multiboot magic=0x2BADB002
FOS stage 2: info=0x00009500
FOS stage 2: memory lower=639 KiB, upper=129920 KiB
FOS stage 2: kernel=[0x00100000, 0x00104500)
FOS stage 2: multiboot=[0x00100000, 0x0010000C)
FOS stage 2: text=[0x0010000C, 0x001003D5)
FOS stage 2: rodata=[0x001003D8, 0x001004F3)
FOS stage 2: data=[0x001004F4, 0x001004FC)
FOS stage 2: bss=[0x00100500, 0x00104500)
FOS stage 2: stack=[0x00100500, 0x00104500)
```

地址和内存数值可能不同，但应满足：

- `Multiboot magic` 必须是 `0x2BADB002`。
- `info` 是一个非零的 32-bit 地址。
- `kernel` 范围从 `0x00100000` 开始。
- 各个 section 范围都在 `kernel` 范围之内。
- `stack` 范围位于 `.bss` 内，大小是 16 KiB。
- `text`、`rodata`、`data` 的结束地址到下一个 section 的起始地址之间可能有对齐填充。

按 `Ctrl-C` 结束 QEMU。

## 8. 用 ELF 工具核对输出

现在回到宿主机工具，确认内核打印的地址和 ELF 文件一致。

### 8.1 查看符号

```bash
nm -n build/fos.elf | grep -E '(_start|kernel_main|multiboot_|kernel_stack_|__kernel_|__text_|__rodata_|__data_|__bss_|__multiboot_)'
```

应能看到类似：

```text
00100000 R __kernel_start
00100000 R __multiboot_start
0010000c R __multiboot_end
0010000c T _start
0010000c T __text_start
...
00100500 B kernel_stack_bottom
00104500 B kernel_stack_top
```

符号后面的字母表示类型：

- `T`：代码符号。
- `R`：只读数据或地址符号。
- `D`：已初始化数据。
- `B`：未初始化数据，通常位于 `.bss`。

### 8.2 查看 section table

```bash
readelf -SW build/fos.elf
```

找到 `.multiboot`、`.text`、`.rodata`、`.data`、`.bss`，比较：

- `Address`：section 的虚拟地址。
- `Offset`：section 在文件中的偏移。
- `Size`：section 大小。

`.bss` 的 `Size` 是运行时大小，但文件偏移和文件内容不能按普通 section 理解，因为它使用 `NOLOAD`。

### 8.3 查看 LOAD segment

```bash
readelf -lW build/fos.elf
```

重点观察：

- 哪些 section 被放进同一个 LOAD segment。
- `VirtAddr` 和 `PhysAddr` 是否相同。
- `FileSiz` 与 `MemSiz` 是否不同；`.bss` 会让 `MemSiz` 大于 `FileSiz`。

当前脚本可能产生一个 RWX LOAD segment。这是本章已知现象，不影响运行。

### 8.4 查看入口指令

```bash
objdump -d -Mintel build/fos.elf | sed -n '/<_start>:/,+20p'
```

应能看到类似：

```asm
mov DWORD PTR ds:0x1004f4, eax
mov DWORD PTR ds:0x1004f8, ebx
cli
mov esp, 0x104500
and esp, 0xfffffff0
call 0x10026e <kernel_main>
```

前两条指令保存 Multiboot 信息，后面设置栈并进入 C 代码。实际地址取决于链接结果。

## 9. 用 GDB 观察启动瞬间

第一章的一键调试会自动停在 `kernel_main`。如果想看 `_start` 刚执行时的寄存器，使用手动 GDB 更直接。

第一个终端：

```bash
python3 scripts/qemu_debug.py build/fos.elf
```

第二个终端：

```bash
gdb build/fos.elf
```

依次执行：

```gdb
set architecture i386
set disassembly-flavor intel
target remote 127.0.0.1:1234
hbreak _start
continue
info registers eax ebx eip esp
```

预期：

- `EAX = 0x2badb002`。
- `EBX` 是 Multiboot information structure 的地址。
- `EIP` 位于 `_start`。

单步执行两次：

```gdb
si
si
x/wx &multiboot_magic
x/wx &multiboot_info
```

应看到保存后的魔数和信息地址。

继续到 C 函数：

```gdb
hbreak kernel_main
continue
print/x multiboot_magic
print/x multiboot_info
x/3wx multiboot_info
info registers esp
bt
```

`x/3wx multiboot_info` 会显示 `flags`、`mem_lower`、`mem_upper` 三个字段。`bt` 应能看到 `kernel_main` 和 `_start` 附近的调用关系。

调试结束后：

```gdb
detach
quit
```

回到 QEMU 终端按 `Ctrl-C`。

## 10. 本章需要建立的内存模型

可以把当前内核布局理解成：

```text
高地址
┌─────────────────────────────┐
│ .bss                        │
│ 栈、零初始化变量             │
├─────────────────────────────┤
│ .data                       │
│ 初始值非零变量               │
├─────────────────────────────┤
│ .rodata                     │
│ 字符串等只读数据             │
├─────────────────────────────┤
│ .text                       │
│ _start、kernel_main 等代码   │
├─────────────────────────────┤
│ .multiboot                  │
│ Multiboot 1 加载头           │
└─────────────────────────────┘
0x100000
```

实际地址之间可能有对齐填充，不会严格一个挨一个。

还要记住：

- `.bss` 不占文件字节，但占运行时内存。
- 栈向低地址增长，所以栈顶是高地址，栈底是低地址。
- `call` 会把返回地址压栈，C 函数调用还会保存寄存器、局部变量等，因此栈消耗不能简单按“每次调用 4 字节”计算。
- 当前没有开启分页，链接地址、虚拟地址和物理地址一致。
- 当前没有堆分配器，不能使用 `malloc`；后续内存管理章节再引入内核堆。

### 10.1 GRUB 在完整启动链中的位置

本章仍然由 QEMU 的 `-kernel` 直接加载 Multiboot ELF：

```text
QEMU → 识别 Multiboot 头 → 加载 ELF → 进入 _start
```

以后从磁盘或 ISO 启动时，链路通常是：

```text
BIOS/UEFI → GRUB → 按 Multiboot 约定加载内核 → 进入 _start
```

两种方式进入 `_start` 后，看到的启动约定相同。本章使用 `grub-file --is-x86-multiboot` 只是检查 ELF 是否符合 Multiboot 1 格式，并不代表已经完成 GRUB 或 ISO 启动。

## 11. 常见问题

### 输出 `invalid Multiboot magic`

最常见原因是把头魔数 `0x1BADB002` 当成了启动信息魔数。进入 `_start` 时 `EAX` 应该是：

```text
0x2BADB002
```

如果仍然错误，用 GDB 在 `_start` 入口检查 `EAX`，确认 QEMU 是否按照 Multiboot 1 约定加载 ELF。

### `info` 地址看起来不对，或读取内存时行为异常

检查：

1. 是否在 `_start` 一开始就保存了 EBX。
2. 是否在保存 EBX 之前调用了其他函数。
3. `multiboot_info` 是否真的定义在 `.data` 中。
4. 链接后 `multiboot_info` 的地址是否位于已加载 section 内。

### 链接提示 `undefined reference to __text_start`

说明 C 代码声明了链接符号，但链接脚本没有定义。检查符号是否写在各 section 内部，以及是否重新执行了完整链接。

只修改 `main.c` 后增量构建通常会重新链接；如果符号仍然缺失，可以执行：

```bash
cmake --build build --clean-first
```

### 打印的 section 范围包含很大空洞

先检查 `.bss` 大小。当前栈预留了 16 KiB，因此 `.bss` 和 `kernel` 范围看起来比较大会是正常现象。

section 之间的少量空洞通常来自对齐要求，不需要强行消除。

### QEMU 没有任何输出

按顺序检查：

1. 是否先调用 `serial_init()`。
2. 是否使用了最新的 `build/fos.elf`。
3. 是否在魔数检查前就进入死循环。
4. `serial_write_hex` 和 `serial_write_dec` 是否调用了 `serial_write`。
5. QEMU 是否使用 `-serial stdio`。

### 出现 `LOAD segment with RWX permissions`

这是当前简单链接脚本的已知警告，不代表构建失败。本章先关注地址布局；后续学习段权限和内存保护时再处理。

## 12. 练习

### 练习一：打印 section 大小

增加一个函数，把每个 section 的结束地址减去起始地址，以十进制或十六进制输出。

验收：能够从输出解释为什么 `.bss` 远大于 `.text`。

### 练习二：验证内存信息标志

在读取 `mem_lower` 和 `mem_upper` 前，先打印：

```c
serial_write("FOS stage 2: info flags=");
serial_write_hex(info->flags);
serial_write("\n");
```

验收：找到表示低内存和 upper memory 有效的 bit，并说明当前值为什么包含它。

### 练习三：用 GDB 验证栈范围

在 `kernel_main` 入口执行：

```gdb
info registers esp
p/x (unsigned int)&kernel_stack_bottom
p/x (unsigned int)&kernel_stack_top
```

验收：确认 `ESP` 位于：

```text
[kernel_stack_bottom, kernel_stack_top)
```

并且随着函数调用，`ESP` 总体向低地址变化。

### 练习四：故意破坏启动信息保存

临时注释掉保存 `EBX` 的指令，重新构建运行。

验收：`info` 的值可能变成 0 或其他寄存器的残留值。然后恢复代码，确认输出恢复正常。这个练习帮助你理解为什么启动寄存器必须最早保存。

## 13. 本章完成标准

完成后，应该能够：

- [ ] 说明 `0x1BADB002` 和 `0x2BADB002` 的区别。
- [ ] 知道 `_start` 入口时 `EAX` 和 `EBX` 分别保存什么。
- [ ] 从 Multiboot information structure 读取基本内存信息。
- [ ] 使用链接脚本导出 section 和栈的边界符号。
- [ ] 解释 `.bss` 为什么不占文件字节却占运行时内存。
- [ ] 使用 `readelf -SW`、`readelf -lW`、`nm -n` 核对布局。
- [ ] 使用 GDB 在 `_start` 观察 `EAX`、`EBX` 和 `ESP`。
- [ ] 说清楚当前 QEMU `-kernel` 启动与以后 GRUB 启动的共同约定。

达到这些标准后，再进入中断与基本设备阶段。下一章才会开始准备 IDT、异常处理和硬件中断，不会提前加入进程、分页或完整内存管理。
