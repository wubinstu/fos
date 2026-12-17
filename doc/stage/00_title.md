# FOS 开发教程：总体纲领

> 状态：第二阶段开放学习。
>
> 安装准备见 [环境安装](../env_install.md)，第一阶段见
> [01：第一个能输出、能调试的内核](01_first_kernel.md)，当前阶段见
> [02：启动约定与内存布局](02_boot_and_memory_layout.md)。
> 第一章原始快照与工程化快照的差异见
> [第一阶段偏离说明](01_first_kernel_deviation.md)。

## 1. 这套教程怎么学

目标不是一次学完操作系统，而是先熟悉一条完整的开发链路：

```text
写代码 → 配置构建 → 编译链接 → 启动虚拟机 → 观察结果 → 调试 → 修改
```

之后每加入一个功能，都重复这条链路。这样学到的不只是某段内核代码，而是以后自己写功能时也能独立使用的工作方法。

学习约定：

1. 按阶段学习，不提前制作 ISO、不提前实现复杂功能。
2. 教程中的代码建议亲手输入，不要只复制粘贴。
3. 每个阶段都必须产生一个可见、可验证的结果。
4. 先让结果正确，再理解优化；遇到问题先看最后输出的错误。
5. 每完成一个阶段，保留一个能运行的版本。Git 提交由你自己决定。

## 2. 当前起点

第一阶段已经完成：

- 使用 CMake + Ninja 构建带符号的 32-bit freestanding ELF。
- 通过最小 Multiboot 1 头让 QEMU 加载内核。
- 在 COM1 串口看到内核输出。
- 使用 GDB 连接 QEMU，并暂停到 `kernel_main`。
- 已经建立一键调试配置和本地工作区扩展。

`test/env_install/` 仍然保留为环境探针。第二阶段从 `fos-engineered-chapter-01` 开始，重点观察启动约定和内存布局，不改变第一阶段的构建与调试链路。

## 3. 阶段总览

| 阶段 | 主题 | 阶段成果 | 状态 |
|---|---|---|---|
| 01 | 第一个正式内核 | CMake 构建内核，QEMU 串口输出，GDB 断点调试 | 已完成 |
| 02 | 启动约定与内存布局 | 读取 Multiboot 信息，导出链接符号，观察 section 与栈 | 现在学习 |
| 03 | 中断与基本设备 | IDT、异常处理、定时器、键盘输入 | 后续开放 |
| 04 | 内存管理 | 物理内存分配、分页、内核堆 | 后续开放 |
| 05 | 进程与调度 | 任务、上下文切换、简单调度器 | 后续开放 |
| 06 | 文件系统与交互 | 简单文件系统、shell、用户命令 | 后续开放 |
| 07 | 完整镜像与工程化 | ISO、测试、日志、更完整的构建流程 | 后续开放 |

后续章节不会提前展开。等当前阶段熟悉后，再写下一阶段的详细教程。

### 快照 tag 约定

每章保留两个固定快照：

- `fos-raw-doc-chapter-NN`：跟着文档手抄代码后的原始状态。
- `fos-engineered-chapter-NN`：加入工具链调整、练习和个性化调试配置后的工程化状态。

偏离说明只描述这两个 tag 之间的闭区间，不跟随主分支更新。这样教程保持稳定，主分支也可以继续开发。

## 4. 当前目录是否合理

当前结构基本合理，只需要随开发阶段逐步增加内容：

```text
fos/
├── CMakeLists.txt          # 项目构建入口
├── doc/
│   ├── env_install.md      # 只讲环境安装和基础验证
│   └── stage/
│       ├── 00_title.md     # 总体路线，本文件
│       ├── 01_first_kernel.md
│       ├── 01_first_kernel_deviation.md
│       └── 02_boot_and_memory_layout.md
├── scripts/                # 格式化、运行、调试等辅助脚本
├── src/
│   └── kernel/             # 正式内核源码
├── test/
│   ├── env_install/        # 环境探针和安装脚本
│   └── assembly_play/      # 宿主 Linux 内联汇编练习
├── .vscode/
│   ├── extensions/
│   │   └── fos-debug-button/  # 本地工作区扩展源码
│   ├── launch.json         # 内核调试配置
│   ├── tasks.json          # 构建、运行和调试任务
│   └── settings.json
├── build/                  # CMake 生成目录，不手工管理
└── .cache/                 # 工具缓存，不手工管理
```

第一阶段的 `src/` 结构是：

```text
src/
└── kernel/
    ├── boot.S              # 内核入口和栈初始化
    ├── main.c              # 内核主逻辑
    └── linker.ld           # 链接布局
```

暂时不需要大改目录。等出现真正的自动化测试后，再考虑把 `test/` 分成 `test/unit/`、`test/integration/`；现在分太细只会增加学习成本。

## 5. 构建系统怎么选

**当前继续使用 CMake，生成器选 Ninja。**

三者职责不同：

| 工具 | 职责 |
|---|---|
| CMake | 描述“有哪些目标、使用哪些编译选项、生成什么文件” |
| Ninja | 快速执行 CMake 生成的构建任务 |
| Python/Shell 脚本 | 封装“运行 QEMU、调试、制作镜像”等操作 |

不需要现在手写 Makefile。Makefile 不是学习内核的必经之路，而且 CMake 最终也可能生成 Makefile 或 Ninja 文件；同时维护两套构建描述容易产生不一致。

也不建议现在自己写一套构建脚本替代 CMake。脚本只负责启动和调试，编译仍然交给 CMake：

```text
CMake + Ninja：构建
scripts/*.py：运行和调试
QEMU：执行内核
GDB：观察内核
```

## 6. code-server 中的调试模型

这里最容易混淆的是：**CMake Tools 会构建，但内核不是直接在宿主机上运行的程序。**

普通 CMake 程序的调试过程通常是：

```text
CMake 启动程序 → GDB 调试这个进程
```

内核的调试过程是：

```text
CMake 构建带符号的 fos.elf
        ↓
QEMU 通过 Multiboot 1 加载 fos.elf，并开放 GDB stub
        ↓
GDB 连接 QEMU 的 1234 端口
        ↓
GDB 查看 fos.elf 的符号和源码
```

因此：

- 可以用 CMake Tools 选择构建目标、点击构建。
- 不要用 CMake Tools 默认的“直接启动目标”方式调试内核。
- 第一阶段已创建一个独立的 VS Code 调试配置：先启动 QEMU，再让 GDB 连接它。
- GDB 看到的是 QEMU 中的虚拟 CPU，不是宿主机进程。

## 7. 第一阶段的完成标准

完成 [01](01_first_kernel.md) 后，应该能够：

- [ ] 用自己的 CMake 配置生成带符号的 `build/fos.elf`。
- [ ] 说明为什么内核不使用宿主机的 C 标准库。
- [ ] 启动 QEMU，并在终端看到内核输出。
- [ ] 知道 KVM 不可用时如何退回 TCG。
- [ ] 在 `kernel_main` 设置断点并暂停执行。
- [ ] 使用 GDB 查看当前源码位置和变量。
- [ ] 说清楚 CMake、QEMU、GDB 各自负责什么。

达到这些标准后，再进入启动约定与内存布局阶段。

## 8. 第二阶段的完成标准

完成 [02](02_boot_and_memory_layout.md) 后，应该能够：

- [ ] 区分 Multiboot 头魔数 `0x1BADB002` 和启动信息魔数 `0x2BADB002`。
- [ ] 说明 `_start` 入口时 `EAX` 和 `EBX` 的含义。
- [ ] 从 Multiboot information structure 读取基本内存信息。
- [ ] 使用链接脚本导出 section 和栈的边界符号。
- [ ] 解释 `.bss` 的文件大小与运行时内存大小的区别。
- [ ] 使用 `readelf`、`nm` 和 `objdump` 核对内核布局。
- [ ] 使用 GDB 在 `_start` 观察 `EAX`、`EBX` 和 `ESP`。
- [ ] 说清楚 QEMU `-kernel` 启动与以后 GRUB 启动的共同约定。

达到这些标准后，再进入中断与基本设备阶段。
