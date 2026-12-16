# 第一阶段偏离说明

> 对应教程：[01_first_kernel.md](01_first_kernel.md)
>
> 固定区间：`fos-raw-doc-chapter-01` → `fos-engineered-chapter-01`

## 1. 适用范围

本文件只描述 **`fos-raw-doc-chapter-01` 原始文档快照** 与 **`fos-engineered-chapter-01` 工程化快照** 之间的差异。

这是一个闭区间，不依赖“下一个 tag 何时创建”，也不描述当前工作区。`fos-engineered-chapter-01` 之后的修改属于后续开发；如果需要记录，请另建阶段说明，不要继续扩展本文件。

## 2. 两个快照分别是什么

| tag | 状态 |
|---|---|
| `fos-raw-doc-chapter-01` | 跟着第一章手抄代码后的原始状态 |
| `fos-engineered-chapter-01` | 加入工具链调整、Python 脚本、自动路径调试配置、工作区扩展和练习后的状态 |

原始快照保留学习时的样子；工程化快照保留第一阶段结束时的工具和练习。两者都不会随主分支变化。

## 3. 区间内的主要差异

### 3.1 QEMU 启动脚本改为 Python

原始快照使用：

- `scripts/run_qume.sh`
- `scripts/debug_qemu.sh`

工程化快照改为：

- `scripts/qemu_run.py`
- `scripts/qemu_debug.py`
- `scripts/qemu_common.py`

并增加 CMake 目标：

```bash
cmake --build build --target qemu-run
cmake --build build --target qemu-debug
```

目的是复用参数解析、KVM 检测和 GDB 地址配置，不改变第一阶段的学习目标。

### 3.2 调试配置改为自动路径和工作区扩展

原始快照使用 `.vscode/launch.json`，并把 `program` 写死为 `build/fos.elf`。

工程化快照仍使用 `.vscode/launch.json`，但做了以下调整：

- 通过 CMake Tools 的 `cmake.launchTargetPath` 和 `targetName: "fos"` 自动获取内核路径。
- 保留 `stopAtConnect`、`hbreak kernel_main` 和 `continue` 的调试行为。
- 增加本地工作区扩展 `fos-debug-button`，点击一次状态栏按钮即可启动 `FOS: QEMU + GDB`。

这些属于快照内的调试体验调整，不是第一章必须理解的内容。

### 3.3 内核输出文字发生变化

教程预期输出：

```text
FOS stage 1: serial output works!
```

工程化快照输出两行，第二行同时演示字符串遇到 `\0` 提前结束：

```text
FOS stage 1: fos kernel main start
FOS stage 1: halt
```

串口输出和调试流程本身不变。

### 3.4 增加学习辅助文件

工程化快照还包含：

- `src/kernel/boot.c`：不参与编译，用 C 语言形式辅助理解 `boot.S`。
- `src/kernel/linker.ld`：增加逐段注释。
- `src/kernel/main.c`：增加内联汇编和串口寄存器注释。
- `test/assembly_play/`：宿主 Linux 上的内联汇编练习。
- `test/env_install/`：由 `test/init/` 重命名，并补充安装脚本。

这些文件用于继续学习，不是第一章的运行前提。

### 3.5 任务栏与维护性调整

工程化快照还包含：

- `ASM_PLAY: CLEAN`、`QEMU: RUN`、`QEMU: DEBUG` 在任务栏显示完整任务名。
- `test/env_install/apt_install.sh` 增加 `set -euo pipefail`。
- `CMakeLists.txt` 最低版本要求调整为 3.30。
- 清理行尾空格和多余末尾空行，保证 `git diff --check` 通过。

这些调整不改变第一章的内核行为。

## 4. 原始快照的已知小问题

`fos-raw-doc-chapter-01` 是历史快照，保留当时的状态：

- 实际脚本名是 `scripts/run_qume.sh`，教程写作 `scripts/run_qemu.sh`。
- `CMakeLists.txt` 最低版本声明为 3.7，但使用了 `target_link_options`；实际需要 CMake 3.13 或更高版本。

复现原始快照时，请以仓库中的实际文件名为准，并使用当前机器上较新的 CMake。工程化快照已经避开这些问题。

## 5. 如何选择代码状态

按第一章原始流程复现：

```bash
git checkout fos-raw-doc-chapter-01
```

查看第一阶段工程化后的状态：

```bash
git checkout fos-engineered-chapter-01
```

回到主分支继续开发：

```bash
git checkout main
```

主分支可以继续变化；两个阶段快照保持不变，通过 tag 对齐。
