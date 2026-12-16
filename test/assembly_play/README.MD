
存放一些用于学习的内联汇编代码。每个文件聚焦一个简单语法点，可以在当前 x64 Linux 上直接运行。

CMake 会自动扫描当前目录的 `*.c`，生成：

- 可执行文件：`build/test/assembly_play/assembly_play_<文件名>`
- 汇编文件：`test/assembly_play/asm/<文件名>.s`

两者都保留 libc，并使用 `-O0 -g`，便于运行和观察内联汇编。

## 示例目录

| 文件 | 演示内容 | 目标名 |
|---|---|---|
| `01_asm_output.c` | `=a` 输出操作数 | `assembly_play_01_asm_output` |
| `02_asm_read_write.c` | `+r` 读写操作数、`cc` | `assembly_play_02_asm_read_write` |
| `03_asm_multiple_operands.c` | 多输入/输出及操作数编号 | `assembly_play_03_asm_multiple_operands` |
| `04_asm_memory_operand.c` | `"m"` 内存操作数 | `assembly_play_04_asm_memory_operand` |
| `05_asm_clobber.c` | 寄存器 clobber、`%%` 转义 | `assembly_play_05_asm_clobber` |
| `06_asm_multiple_outputs.c` | `rdtsc` 多输出 | `assembly_play_06_asm_multiple_outputs` |
| `07_asm_sse_float.c` | XMM/SSE 浮点约束 | `assembly_play_07_asm_sse_float` |
| `08_asm_early_clobber.c` | `&` early-clobber | `assembly_play_08_asm_early_clobber` |
| `09_asm_memory_clobber.c` | `"memory"` 编译器屏障 | `assembly_play_09_asm_memory_clobber` |

## 常用命令

```bash
# 构建全部练习（同时生成可执行文件和 .s）
cmake --build build

# 只构建第一个练习
cmake --build build --target assembly_play_01_asm_output

# 运行
./build/test/assembly_play/assembly_play_01_asm_output

# 查看生成的汇编
less test/assembly_play/asm/01_asm_output.s

# 清理当前目录生成的所有 .s
cmake --build build --target assembly-play-clean
```

