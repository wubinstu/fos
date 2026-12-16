# 第一阶段：第一个能输出、能调试的内核

> 前置条件：已经完成 [环境安装](../env_install.md)，`test/env_install` 的编译和 KVM 启动探针可用。
>
> 本阶段成果：使用 CMake 构建正式内核，在 QEMU 串口看到输出，并用 GDB 暂停到内核函数中。
>
> 本章原始文档快照 tag：`fos-raw-doc-chapter-01`；工程化快照 tag：`fos-engineered-chapter-01`。两者之间的差异见[第一阶段偏离说明](01_first_kernel_deviation.md)。

## 0. 如何把代码对齐到本章

本章有两个固定快照：

| tag | 用途 |
|---|---|
| `fos-raw-doc-chapter-01` | 跟着本章手抄代码后的原始状态 |
| `fos-engineered-chapter-01` | 加入 Python 脚本、自动路径调试配置、一键调试扩展和练习后的工程化状态 |

重新按照本章原始流程学习或复现实验时，切换到 raw 快照：

```bash
git checkout fos-raw-doc-chapter-01
```

想查看第一阶段工程化后的样子，切换到 engineered 快照：

```bash
git checkout fos-engineered-chapter-01
```

想回到继续开发的主分支时：

```bash
git checkout main
```

原始快照中有一个历史拼写问题：实际脚本名是 `scripts/run_qume.sh`，而教程写作 `scripts/run_qemu.sh`。复现 raw 快照时请以仓库中的实际文件名为准。当前主分支已经把脚本改成 Python，不受这个问题影响。

## 1. 这一章学什么

当前 `test/env_install/probe.c` 只做了一件事：进入 `_start` 后无限停机。它能编译，KVM 启动探针也可用，但内核没有任何可观察的效果。

本章把它扩展成一个真正的小内核，完成四件事：

1. 放置一个最小的 Multiboot 1 加载头，让 QEMU 以 32-bit 保护模式加载 ELF。
2. 用汇编入口准备栈，再进入 C 函数。
3. 通过 COM1 串口输出文字。
4. 用 CMake 构建，用 QEMU 运行，用 GDB 观察执行过程。

本章只使用最小 Multiboot 1 头，不展开完整规范。GRUB 和 ISO 仍放到后续阶段。

> 当前机器的 QEMU 10.2 使用 `-kernel` 加载普通 ELF 时会要求 PVH ELF Note；带有 Multiboot 1 头的 ELF 可以正常加载。本章使用 `qemu-system-i386` 模拟 32-bit x86 计算机。

## 2. 先理解几个角色

| 名称 | 在本章中的作用 |
|---|---|
| GCC | 把 C 和汇编编译成 32-bit 目标文件 |
| 链接器 `ld` | 把目标文件链接成内核 ELF，并按照链接脚本放置代码 |
| CMake | 描述内核目标和编译、链接参数 |
| Ninja | 执行 CMake 生成的构建步骤 |
| QEMU | 模拟一台 x86 计算机并加载内核 |
| GDB | 连接 QEMU，查看符号、源码、变量和 CPU 状态 |
| code-server | 提供编辑、构建和调试界面，本身不负责编译或运行内核 |

内核不使用宿主机的 glibc，所以本章会出现 `-ffreestanding`、`-nostdlib` 等参数。它们不是形式主义：普通 Linux 程序的运行依赖操作系统提供堆、栈、入口和系统调用，而这里要写的就是那个“操作系统”。

## 3. 建立正式源码目录

在仓库根目录执行：

```bash
mkdir -p src/kernel
```

暂时保留 `test/env_install/`，它继续作为环境探针。正式内核源码放入：

```text
src/kernel/
├── boot.S
├── main.c
└── linker.ld
```

## 4. 编写汇编入口 `boot.S`

新建 `src/kernel/boot.S`：

```asm
.section .multiboot, "a", @progbits
.align 4

.set MULTIBOOT_MAGIC, 0x1BADB002
.set MULTIBOOT_FLAGS, 0x00000003

.long MULTIBOOT_MAGIC
.long MULTIBOOT_FLAGS
.long -(MULTIBOOT_MAGIC + MULTIBOOT_FLAGS)

.section .text
.code32
.global _start
.type _start, @function

_start:
    cli
    mov $kernel_stack_top, %esp
    and $-16, %esp
    call kernel_main

1:
    hlt
    jmp 1b

.size _start, . - _start

.section .bss
.align 16
.skip 16384
kernel_stack_top:
```

逐行理解：

- `.multiboot`：放置最小 Multiboot 1 头。QEMU 的 `-kernel` 会先识别它，再按 Multiboot 约定把 CPU 置于 32-bit 保护模式。
- 魔数 `0x1BADB002` 标识 Multiboot 1。
- 标志 `0x3` 表示要求 4 KiB 页对齐，并请求加载器提供基本内存信息；本章暂时不使用内存信息。
- 校验和让前三个 32-bit 字段相加后为 0，加载器用它检查头是否有效。
- `.section .text`：把入口代码放入代码段。
- `.code32`：告诉汇编器生成 32-bit 代码。
- `cli`：暂时关闭硬件中断。本章还没有中断处理程序，不能让硬件中断随意打断执行。
- `mov $kernel_stack_top, %esp`：把栈指针指向我们预留的栈顶。
- `and $-16, %esp`：按 16 字节对齐栈，满足常见调用约定。
- `call kernel_main`：进入 C 内核主函数。
- 如果 `kernel_main` 返回，就进入停机循环，而不是跳转到未知位置。
- `.bss` 中预留 16 KiB 栈空间。栈向低地址增长，因此指针从 `kernel_stack_top` 开始。

这里只准备了栈，没有准备标准 C 运行环境。因此 `kernel_main` 返回后不能指望有人替它退出程序。

## 5. 编写 C 内核 `main.c`

新建 `src/kernel/main.c`：

```c
static inline void outb(unsigned short port, unsigned char value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline unsigned char inb(unsigned short port)
{
    unsigned char value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_init(void)
{
    outb(0x3f8 + 1, 0x00);
    outb(0x3f8 + 3, 0x80);
    outb(0x3f8 + 0, 0x03);
    outb(0x3f8 + 1, 0x00);
    outb(0x3f8 + 3, 0x03);
    outb(0x3f8 + 2, 0xc7);
    outb(0x3f8 + 4, 0x0b);
}

static void serial_putc(char c)
{
    while ((inb(0x3f8 + 5) & 0x20) == 0) {
    }
    outb(0x3f8 + 0, (unsigned char)c);
}

static void serial_write(const char *text)
{
    while (*text != '\0') {
        serial_putc(*text++);
    }
}

void kernel_main(void)
{
    const char *message = "FOS stage 1: serial output works!\n";

    serial_init();
    serial_write(message);

    for (;;) {
        __asm__ volatile("hlt");
    }
}
```

关键点：

- COM1 常用 I/O 端口基地址是 `0x3f8`。
- `0x3f8 + 1` 是中断使能寄存器，先关闭串口中断。
- `0x3f8 + 3` 的最高位置 1 时，允许设置波特率分频值。
- 分频值设为 3，对应 38400 波特；QEMU 串口终端通常不依赖这个值，但初始化过程应完整。
- `0x3f8 + 5` 是线路状态寄存器； bit 5 为 1 表示发送保持寄存器为空。
- `serial_putc` 等待设备可发送，再写一个字符。
- `serial_write` 只是逐字符调用 `serial_putc`，没有使用 `printf`。

后续实验可以修改 `message` 字符串、调整输出顺序，或者增加第二个输出函数。

## 6. 编写链接脚本 `linker.ld`

新建 `src/kernel/linker.ld`：

```ld
OUTPUT_FORMAT(elf32-i386)
OUTPUT_ARCH(i386)
ENTRY(_start)

SECTIONS
{
    . = 1M;

    .multiboot : {
        KEEP(*(.multiboot))
    }

    .text : {
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data*)
    }

    .bss (NOLOAD) : {
        *(.bss*)
        *(COMMON)
    }

    /DISCARD/ : {
        *(.comment*)
        *(.note*)
        *(.eh_frame*)
    }
}
```

这个脚本表达了四件事：

1. 最终文件是 32-bit i386 ELF，入口符号是 `_start`。
2. 内核从 1 MiB 物理地址开始布局。这是 x86 传统内核常用的加载区域。
3. `.multiboot` 放在最前面，`KEEP` 防止链接器把没有代码引用的加载头丢弃。
4. `.text`、`.rodata`、`.data`、`.bss` 按顺序放置；`.bss` 使用 `NOLOAD`，不为初始为零的数据在文件中浪费空间。

QEMU 的 `-kernel` 会根据 Multiboot 头加载这个 ELF，并从 ELF 入口 `_start` 进入保护模式。GDB 也使用同一个 ELF 查看符号和源码。

## 7. 给 CMake 添加内核目标

打开仓库根目录的 `CMakeLists.txt`。保留现有内容，只在文件末尾追加：

```cmake
add_executable(fos.elf
    src/kernel/boot.S
    src/kernel/main.c
)

target_compile_options(fos.elf PRIVATE
    -m32
    -ffreestanding
    -fno-pie
    -fno-stack-protector
    -fno-asynchronous-unwind-tables
    -fno-unwind-tables
    $<$<CONFIG:Debug>:-g>
    $<$<CONFIG:Debug>:-O0>
)

target_link_options(fos.elf PRIVATE
    -m32
    -nostdlib
    -no-pie
    -Wl,--build-id=none
    -Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/linker.ld
    -Wl,-e,_start
)
```

这些参数分别解决不同问题：

| 参数 | 原因 |
|---|---|
| `-m32` | 生成 32-bit i386 代码 |
| `-ffreestanding` | 不假定存在宿主 C 标准库运行环境 |
| `-fno-pie`、`-no-pie` | 生成非位置无关内核，并使用固定链接地址 |
| `-fno-stack-protector` | 不链接标准库中的栈保护实现 |
| `-fno-asynchronous-unwind-tables`、`-fno-unwind-tables` | 内核暂不需要 C++ 异常展开信息 |
| `-nostdlib` | 不自动链接 C 运行时和标准库 |
| `-Wl,-T,...` | 使用本项目的链接脚本 |
| `-Wl,-e,_start` | 明确入口为 `_start` |
| Debug 下的 `-g -O0` | 保留源码级调试信息，并避免优化影响单步观察 |

注意：编译和链接选项只作用于 `fos.elf`，不会污染以后可能添加的宿主测试程序。

## 8. 第一次配置和构建

在仓库根目录执行：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

预期结果：

- CMake 配置成功。
- Ninja 编译 `boot.S` 和 `main.c`。
- 链接生成 `build/fos.elf`。

检查产物：

```bash
file build/fos.elf
grub-file --is-x86-multiboot build/fos.elf
```

`fos.elf` 应包含：

```text
ELF 32-bit LSB executable
```

`grub-file --is-x86-multiboot` 如果没有任何输出且返回码为 0，表示 Multiboot 1 头有效。这里只把 GRUB 当作格式检查工具，不制作 ISO。

如果这里失败，先不要启动 QEMU。构建失败时通常看第一条真正的 error，而不是最后一条总结。

## 9. 在 CMake Tools 中做同样的事

在 code-server 中：

1. 打开仓库根目录。
2. 按 `Ctrl+Shift+P`。
3. 执行 `CMake: Select a Kit`。
4. 选择本机的 GCC。这里不需要另找 x86 交叉编译器，当前 GCC 已支持 `-m32`。
5. 执行 `CMake: Select Variant`，选择 `Debug`。
6. 执行 `CMake: Set Build Target`，选择 `fos.elf`。
7. 点击状态栏的 Build，或执行 `CMake: Build`。

终端命令和 CMake Tools 做的是同一件事。熟悉之后，可以优先使用图形按钮，但出现问题时仍要会看终端中的完整命令。

> 此时不要点击 CMake Tools 默认的运行或调试按钮来启动 `fos.elf`。它是内核，不是宿主机可执行程序。

## 10. 编写运行脚本

Shell 脚本只封装 QEMU，不承担构建工作。

新建 `scripts/qemu_run.sh`：

```bash
#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF_FILE="$ROOT_DIR/build/fos.elf"

if [[ ! -f "$ELF_FILE" ]]; then
    echo "Missing $ELF_FILE. Run: cmake --build build" >&2
    exit 1
fi

ACCEL_ARGS=()
if [[ -r /dev/kvm && -w /dev/kvm ]]; then
    ACCEL_ARGS=(-accel kvm)
fi

exec qemu-system-i386 \
    "${ACCEL_ARGS[@]}" \
    -kernel "$ELF_FILE" \
    -display none \
    -serial stdio \
    -monitor none \
    -no-reboot
```

赋予执行权限：

```bash
chmod +x scripts/qemu_run.sh
```

运行：

```bash
./scripts/qemu_run.sh
```

预期看到：

```text
FOS stage 1: serial output works!
```

随后内核进入停机循环，终端没有新输出是正常的。按 `Ctrl-C` 结束 QEMU。

脚本在 `/dev/kvm` 可读写时自动启用 KVM，否则使用 QEMU 默认的 TCG。这样不需要为“今天有没有 KVM”维护两套命令。

启动参数的含义：

- `-kernel build/fos.elf`：让 QEMU 读取 ELF，并根据 Multiboot 头加载内核。
- `-display none`：不创建图形窗口。
- `-serial stdio`：把 COM1 串口连接到当前终端。
- `-monitor none`：关闭 QEMU 监控器，避免它和串口争用标准输入。
- `-no-reboot`：内核异常重启时直接退出，便于发现问题。

这里使用 `qemu-system-i386`，而不是 `qemu-system-x86_64`。虽然宿主机是 64-bit，但本章要模拟的是一台 32-bit x86 计算机。

此时还没有使用 GRUB 或 ISO；QEMU 自己承担了 Multiboot 加载器的角色。第二阶段再解释完整启动链。

## 11. 编写调试启动脚本

新建 `scripts/qemu_debug.sh`：

```bash
#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF_FILE="$ROOT_DIR/build/fos.elf"

if [[ ! -f "$ELF_FILE" ]]; then
    echo "Missing $ELF_FILE. Run: cmake --build build" >&2
    exit 1
fi

ACCEL_ARGS=()
if [[ -r /dev/kvm && -w /dev/kvm ]]; then
    ACCEL_ARGS=(-accel kvm)
fi

echo "Starting QEMU with GDB stub on port 1234"
echo "QEMU_READY"

exec qemu-system-i386 \
    "${ACCEL_ARGS[@]}" \
    -kernel "$ELF_FILE" \
    -display none \
    -serial stdio \
    -monitor none \
    -no-reboot \
    -gdb tcp::1234 \
    -S
```

赋予执行权限：

```bash
chmod +x scripts/qemu_debug.sh
```

两个新增参数的含义：

- `-gdb tcp::1234`：在本机 1234 端口开放 GDB 调试服务。
- `-S`：QEMU 加载内核后立即暂停，等待 GDB 连接。

`QEMU_READY` 只是给 VS Code 的后台任务一个“已经准备好”的信号，不是内核输出。内核真正的输出仍然是 `FOS stage 1: ...`。

## 12. 先在终端里手动调试一次

在第一个终端启动 QEMU：

```bash
./scripts/qemu_debug.sh
```

它应该停住，不输出内核文字，因为 CPU 正等待 GDB。

另开一个终端，进入仓库根目录：

```bash
gdb build/fos.elf
```

进入 GDB 后依次执行：

```gdb
set architecture i386
set disassembly-flavor intel
target remote :1234
hbreak kernel_main
continue
```

现在应停在 `main.c` 的 `kernel_main` 函数中。继续试：

```gdb
next
next
print message
x/s message
bt
info registers eip
```

说明：

- `hbreak kernel_main`：在函数入口设置硬件断点。这是手动 GDB 流程使用的断点方式；第 13 节的 VS Code 图形界面调试则优先使用编辑器中的断点。
- `continue`：让虚拟 CPU 运行到断点。
- `next`：执行一行源码，但不进入函数内部。
- `print message`：查看指针变量。
- `x/s message`：查看指针指向的字符串。
- `bt`：查看调用栈，应能看到 `kernel_main` 和 `_start` 附近的信息。
- `info registers eip`：查看当前指令指针。

继续运行：

```gdb
continue
```

切换回 QEMU 终端，应看到：

```text
FOS stage 1: serial output works!
```

结束调试时，在 GDB 中执行：

```gdb
detach
quit
```

再回到 QEMU 终端按 `Ctrl-C`。若想验证完整断点流程，可以重新启动 QEMU 再重复一次。

## 13. 配置 code-server 一键调试

手动调试能工作后，再把同样流程放进 VS Code。

新建 `.vscode/tasks.json`：

```json
{
    "version": "2.0.0",
    "tasks": [
        {
            "label": "FOS: BUILD",
            "type": "shell",
            "command": "cmake",
            "args": ["--build", "${workspaceFolder}/build"],
            "options": {
                "cwd": "${workspaceFolder}"
            },
            "group": "build",
            "problemMatcher": []
        },
        {
            "label": "QEMU: RUN",
            "type": "shell",
            "command": "${workspaceFolder}/scripts/qemu_run.sh",
            "options": {
                "cwd": "${workspaceFolder}"
            },
            "problemMatcher": []
        },
        {
            "label": "QEMU: DEBUG",
            "type": "shell",
            "command": "${workspaceFolder}/scripts/qemu_debug.sh",
            "options": {
                "cwd": "${workspaceFolder}"
            },
            "isBackground": true,
            "problemMatcher": {
                "owner": "qemu",
                "pattern": {
                    "regexp": "^(?!)(.*)$",
                    "message": 1
                },
                "background": {
                    "activeOnStart": true,
                    "beginsPattern": "^Starting QEMU",
                    "endsPattern": "^QEMU_READY$"
                }
            }
        }
    ]
}
```

新建 `.vscode/launch.json`：

```json
{
    "version": "0.2.0",
    "configurations": [
        {
            "name": "FOS: QEMU + GDB",
            "type": "cppdbg",
            "request": "launch",
            "program": "${workspaceFolder}/build/fos.elf",
            "args": [],
            "stopAtEntry": true,
            "stopAtConnect": true,
            "cwd": "${workspaceFolder}",
            "environment": [],
            "externalConsole": false,
            "MIMode": "gdb",
            "miDebuggerPath": "/usr/bin/gdb",
            "miDebuggerServerAddress": "localhost:1234",
            "setupCommands": [
                {
                    "text": "set architecture i386",
                    "ignoreFailures": true
                },
                {
                    "text": "set disassembly-flavor intel",
                    "ignoreFailures": true
                },
                {
                    "text": "set pagination off",
                    "ignoreFailures": true
                }
            ],
            "postRemoteConnectCommands": [
                {
                    "text": "hbreak kernel_main",
                    "ignoreFailures": true
                },
                {
                    "text": "continue",
                    "ignoreFailures": true
                }
            ],
            "preLaunchTask": "QEMU: DEBUG"
        }
    ]
}
```

这个配置没有把 `fos.elf` 当作宿主机程序启动。`miDebuggerServerAddress` 告诉 C++ 调试器连接 QEMU；`program` 用于提供 ELF 和源码符号。`setupCommands` 在远程目标加载前执行，用于设置架构、反汇编风格和分页显示。

当前实际可用的断点方式是在 VS Code 编辑器中点击行号左侧设置图形化断点。`stopAtConnect: true` 让调试器连接 QEMU 后先暂停，方便设置断点并观察启动阶段。`postRemoteConnectCommands` 中的 `hbreak kernel_main` 和 `continue` 是自动设置硬件断点的尝试；在部分 `cppdbg`/QEMU 组合中它们不会按预期生效，因此这里将 `ignoreFailures` 设为 `true`，调试流程不依赖这两条命令。

使用步骤：

1. 先执行一次 `FOS: BUILD`，确保 `build/fos.elf` 是最新的。
2. 打开 `src/kernel/main.c`，在 `kernel_main` 或 `serial_write` 的可执行行左侧点击，设置一个红色断点。
3. 按 `F5`，或选择调试配置 `FOS: QEMU + GDB`。
4. VS Code 自动启动 QEMU，再连接 GDB。连接后 CPU 通常先停在复位入口附近，这是正常的。
5. 如果还没有命中第 2 步设置的断点，按一次 `F5` 继续运行；程序应停在图形化断点处。
6. 命中断点后，可以查看 Variables、Call Stack、Watch 和源码行，按 `F10` 单步。
7. 调试结束后，点击 QEMU 任务终端的停止按钮，避免它继续占用 1234 端口。

如果图形化断点没有命中，不要只检查 `postRemoteConnectCommands` 中的 `hbreak kernel_main`。先确认编辑器中的断点是红色的、当前构建是 Debug，并且在连接 QEMU 后执行过继续运行。也可以使用第 12 节的手动 GDB 流程，通过 `hbreak kernel_main` 或 `hbreak serial_write` 验证目标代码是否能够命中硬件断点。

如果按 `F5` 提示端口已被占用，通常是上一次 QEMU 还没结束。先停止旧任务，不要连续启动多个调试虚拟机。

> 浏览器可能拦截某些 `F` 键或 `Ctrl` 快捷键。如果 code-server 没有响应，可以使用顶部的 Run and Debug 菜单，或在终端使用第 12 节的手动 GDB 流程。

## 14. 常见问题

### CMake 提示找不到编译器或 32-bit 支持

确认已经安装：

```bash
sudo apt install build-essential gcc-multilib g++-multilib
```

然后删除本次构建生成目录并重新配置。这里可以安全地重新生成 `build/`：

```bash
rm -rf build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

`build/` 是生成目录，不是源码。以后清理它不会丢失 `src/`、`doc/` 或脚本。

### 链接时出现架构不匹配

检查 `fos.elf` 的编译和链接参数是否都包含 `-m32`。不能只给编译加 `-m32`，链接阶段也必须生成 32-bit ELF。

### `file` 显示的是 64-bit 可执行文件

说明 `-m32` 没有正确应用到全部目标。检查根目录 `CMakeLists.txt` 末尾的 `target_compile_options` 和 `target_link_options`，然后重新配置、构建。

### 链接时提示 `LOAD segment with RWX permissions`

这是当前简单链接脚本把代码和数据放进同一个可加载段产生的警告，不代表构建失败，也不影响本章运行。后续学习链接脚本和内存保护时，再把段拆成只读代码段与可写数据段。

### QEMU 能启动，但看不到输出

依次检查：

1. 是否使用了 `-serial stdio`。
2. 是否把 `-serial` 和 `-monitor` 同时设为 `stdio`，导致终端输入输出冲突。本章使用 `-monitor none`。
3. `serial_init()` 是否在 `serial_write()` 之前调用。
4. 输出是否错误地写到了 VGA 文本缓冲区而不是 COM1。
5. 运行的是不是最新的 `build/fos.elf`。

### GDB 停不下来

VS Code 图形界面调试优先使用编辑器中的断点。依次确认：

- QEMU 使用了 `-gdb tcp::1234 -S`。
- GDB 已经通过 `target remote :1234` 或 `miDebuggerServerAddress` 连接目标。
- 构建类型是 `Debug`，ELF 中保留符号。
- 编辑器行号左侧的断点已变成红色，并且设置在 `kernel_main` 或 `serial_write` 的可执行行。
- 连接 QEMU 后执行过 `F5`/继续运行。`stopAtConnect: true` 会先停在复位入口附近，这不代表断点无效。
- 如果使用第 12 节的手动 GDB 流程，函数名应为 `kernel_main` 或 `serial_write`，不是 `_start`。

`postRemoteConnectCommands` 中的自动 `hbreak kernel_main` 在部分环境中不会命中；只要图形化断点能够停下并支持单步，就可以继续本章练习，不必把自动硬件断点作为验收条件。

### GDB 提示没有源码或行号

重新用 Debug 配置构建：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --clean-first
```

然后重新启动 QEMU 和 GDB。Release 构建可能没有足够信息，不适合本章的源码级调试。

### 调试配置提示找不到 `cppdbg`

说明 code-server 中还没有 C/C++ 扩展。安装提供 `cppdbg` 的 C/C++ 扩展后重新加载窗口；手动 GDB 调试不依赖这个扩展，可以先用第 12 节验证。

## 15. 自己动手完成这三个练习

不要只满足于看到一次输出。完成下面练习，才能说明你掌握了基本流程。

### 练习一：改变输出

修改 `message`，让终端输出两行，例如：

```text
FOS stage 1: serial output works!
Hello from my kernel!
```

提示：可以调用两次 `serial_write`，也可以使用两个以 `\n` 结尾的字符串。

验收：重新构建、运行，终端出现两行文字。

### 练习二：观察函数调用

在 `serial_write` 函数入口设置断点，单步观察：

- `text` 指针指向什么。
- `*text` 是什么字符。
- 执行 `text++` 后指针如何变化。

验收：能够解释为什么 `while (*text != '\0')` 可以遍历字符串。

### 练习三：故意制造一个问题

临时把 `serial_write(message)` 注释掉，重新构建并运行。

验收：QEMU 仍能启动，但终端没有预期输出。然后恢复代码，确认输出回来。这个练习帮助你区分“虚拟机启动了”和“内核逻辑正确执行了”。

## 16. 本章验收清单

- [x] 我理解了 `_start` 为什么要准备栈。
- [x] 我能用 CMake + Ninja 生成带符号的 32-bit `build/fos.elf`。
- [x] 我能在 QEMU 串口看到 `FOS stage 1: serial output works!`。
- [x] 我知道 KVM 和 TCG 的区别，脚本能自动选择。
- [x] 我能在 `kernel_main` 或 `serial_write` 中设置 GDB 断点。
- [x] 我能查看变量、字符串、调用栈和指令指针。
- [x] 我知道 CMake 负责构建，QEMU 负责运行，GDB 负责观察。
- [x] 我完成了至少一个练习。

全部完成后，再进入下一阶段的启动约定与内存布局学习。下一阶段会解释：QEMU 当前怎样加载 ELF、GRUB 怎样加载内核，以及链接脚本中的地址为什么这样安排。
