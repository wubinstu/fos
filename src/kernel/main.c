
// Output Byte, 向一个 I/O 端口写一个字节
// Input Byte, 从一个 I/O 端口读一个字节
//
// outb / inb   8 位
// outw / inw   16 位
// outl / inl   32 位
// x86 的 outb 通常有两种形式:
// outb %al, %dx # 把 AL 中的字节写到 DX 指定的端口
// outb $立即数, $端口立即数
// inb 则是:
// inb %dx, %al
//
// 为什么 CPU 要通过端口访问串口? 因为串口控制器不是普通内存
// 访问设备通常有两种方式:
// 端口 I/O
// 使用: inb, outb
// 通过 I/O 端口地址访问设备
// 这里 COM1 串口使用的就是这种方式
// MMIO Memory-Mapped I/O， 内存映射 I/O
// 设备的寄存器被映射到某些物理地址, CPU 像访问内存一样读写:
// movl $value, device_register
// 很多 GPU, PCI 设备, ARM SoC 外设使用 MMIO
// x86 传统串口则使用端口 I/O

// __asm__ 是关键字吗?
// __asm__ 是 GCC 扩展关键字, 可以理解为 GNU 风格的汇编关键字
// GCC 通常同时支持: asm(...)
//
// 基础内联汇编和扩展内联汇编
// 基础形式
// __asm__("nop"); 这叫基础内联汇编 它只是把一段固定的汇编插进去
// 扩展形式
// __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port)); 是扩展内联汇编, 因为它有操作数
// 完整结构是:
// asm volatile (
//     "汇编模板"
//     : 输出操作数
//     : 输入操作数
//     : 被修改的寄存器或内存
// );
//
// 对应:
// __asm__ volatile (
//     "outb %0, %1"      // 汇编模板
//     :                  // 后面开始输出操作数
//     :                  // 输出为空，后面开始输入操作数
//     "a"(value),        // 输入操作数 0
//     "Nd"(port)         // 输入操作数 1
// );                     // 没有 clobber 部分
//
// 冒号可以这样理解:
// 模板 : 输出 : 输入 : 破坏说明
// outb 没有输出, 所以是:
// 模板 : (空输出) : 输入
//
// volatile 告诉 GCC:
// 这段汇编有副作用, 不要因为 "计算结果没被使用" 而删除它, 也不要随意合并它

// %0, %1 是占位符吗?
// 可以类比 printf 的占位符, 但不是同一种东西
// printf("%d", value); // %d 是运行时由 C 库解析的格式说明符
// 而: "outb %0, %1" 中的 %0, %1 是 GCC 在编译时处理的操作数占位符
// GCC 会把它们替换成合适的寄存器或立即数
// 例如可能生成:
// outb %al, %dx
// 或者:
// outb $3, $1016
// 操作数如何编号?
// 编号顺序是:
// 1. 先编号输出操作数
// 2. 再编号输入操作数
// 3. 从 %0 开始
//
// outb 的情况
// "outb %0, %1" : : "a"(value), "Nd"(port)
// 没有输出操作数
// 输入操作数:
// %0 = value
// %1 = port
// 所以 outb %0, %1 展开后概念上是:
// outb value, port
//
// inb 的情况
// "inb %1, %0" : "=a"(value) : "Nd"(port)
// 有一个输出:
// %0 = value
// 有一个输入:
// %1 = port
// 所以: inb %1, %0 表示:
// 从 port 读取一个字节, 写入 value

// "a" 是什么意思?
// "a"(value)
// 中的 "a" 是 GCC 的寄存器约束
// 在 x86 上: "a" → accumulator register
// 根据模式不同, 可能代表：
// 16 位	AX
// 32 位	EAX
// 64 位	RAX
// 但 outb, inb 是字节指令，所以实际使用其中的低 8 位: AL
// 因此 "a"(value) 表示: 把 C 表达式 value 放到 AL 中, 供汇编使用
// 其他常见约束还有:
// (累加寄存器)    "a"  AX/EAX/RAX
// (基址寄存器)    "b"  BX/EBX/RBX
// (计数寄存器)    "c"  CX/ECX/RCX
// (数据寄存器)    "d"  DX/EDX/RDX
// (任意通用寄存器) "r"	 EAX/EBX/ECX/EDX/ESI/EDI/EBP/ESP
// (内存操作数)    "m"  通过地址访问
// (立即数)       "i"  整数常量
//
// "Nd" 是什么意思?
// "Nd"(port) 这是两个约束字母组合成的 "可选方案":
// N 或 d 在 x86 GCC 中, N 表示范围在 0～255 的无符号整数立即数
// 例如:
// 0x3F9 = 1017
// 可以用 N
// d 表示 使用 DX 寄存器
// 在 32 位模式下是 EDX, 端口指令使用其低 16 位 DX
// 为什么是 N 或 d
// 因为 x86 的 outb, inb 接受立即数端口或者 DX 指定的端口
// 所以 GCC 可以选择:
// outb $3, $1016
// 或者
// movw $port, %dx
// outb %al, %dx
// "Nd" 就是在告诉 GCC 这个端口要么能编码成 8 位立即数, 要么放进 DX
//
// "a"(value) 是什么奇怪写法?
// "a"(value) 可以拆成:
// "a" 约束 (value) 对应的 C 表达式
// 它不是函数调用
// 整体表示: 按照 "a" 约束, 把 C 变量 value 提供给汇编
// 类似:
// "r"(x)
// "m"(array[i])
// "i"(constant)
// "f"(double_value)
// 分别表示:
// "r"(x): 把 x 放进某个通用寄存器
// "m"(array[i]): 提供内存地址
// "i"(constant): 提供立即数
// "f"(double_value): 提供浮点寄存器
//
// "=a" 是反向赋值吗?
// "=a"(value) 这里的 = 表示这是一个输出操作数
// 可以理解为: 汇编 → C 变量
// 对比 "a"(value) 没有 =, 表示 C 变量 → 汇编
// 所以 "=a"(value) 表示汇编执行完后, 把 AL 中的结果写回 C 变量 value
// 在 inb 中:
// unsigned char value;
// __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
// 执行过程是:
// - GCC 为输出准备 AL
// - 执行 inb %dx, %al
// - AL 中得到端口数据
// - GCC 把 AL 写回 C 变量 value
// - return value
//
// 能不能传浮点数, 字符串, 奇怪类型?
// 可以传给内联汇编, 但必须使用正确的约束和汇编模板
// 如果继续使用当前约束, 大多数奇怪类型没有意义, 甚至会编译失败
// ==============================================浮点数
// "a"(3.14)
// "a" 是通用整数寄存器约束, 不能正常承载 float/double, GCC 很可能报:
// impossible constraint in 'asm'
// 浮点通常需要使用:
// "t"  x87 浮点栈
// "x"  SSE 寄存器
// 例如 x87 约束:
// "t"(value)
// ===============================================字符串
// 字符串 "a"(text) 如果 text 是 char *text;
// 那么送进寄存器的是指针值, 不是字符串内容
// 如果模板是 movb (%0), %al
// 才可以读取指针指向的第一个字节
// ===============================================整数
// 当前代码语义上要求:
// value 是 8 位数据
// port 是 16 位端口号
// 但不要求源码类型必须严格写成: unsigned char, unsigned short
// 例如 outb(0x3F9, 0);
// 这里的 0 是 int 常量, 也完全没问题
// 因为编译器会根据指令和约束截取合适的部分
// 更准确的类型应该是:
// uint8_t value;
// uint16_t port;
// 但当前裸机代码使用 unsigned char 和 unsigned short 也可以
// 关键不是"类型名字", 而是语义, outb 需要:
// 一个能放入 AL 的 8 位值；
// 一个能放入 DX 或编码成立即数的端口号
// 传一个结构体, 字符串对象或浮点数, 并不能自动获得正确硬件语义

static inline void outb (unsigned short port, unsigned char value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline unsigned char inb (unsigned short port) {
    unsigned char value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_init () {
    // 0x3F8 是什么? 为什么是这些魔法数字?
    // 0x3F8 是传统 PC 上 COM1 串口控制器的 I/O 端口基地址
    // 常见分配是:

    // COM1 0x3F8   IRQ4
    // COM2 0x2F8   IRQ3
    // COM3 0x3E8   IRQ4 等
    // COM4 0x2E8   IRQ3 等
    // QEMU 的默认 PC 兼容机也遵循这个传统

    // 这些数字不是 x86 CPU 指令规定的, 而是:
    // PC 体系结构, 芯片组, BIOS, 操作系统和 QEMU 设备模型共同遵循的设备分配约定
    // CPU 本身并不知道 0x3F8 是串口, 是 QEMU 把这个端口范围交给模拟的 UART 设备处理

    // COM1 通常模拟一个 16550/16550A UART, 异步串行收发器
    // 以基地址 0x3F8 为例:
    //
    // 偏移  端口    DLAB=0 时                                          DLAB=1 时
    // +0	0x3F8	发送保持寄存器 THR / 接收缓冲寄存器 RBR                分频值低字节 DLL
    // +1	0x3F9	中断使能寄存器 IER                                   分频值高字节 DLM
    // +2	0x3FA	FIFO 控制寄存器 FCR / 中断标识寄存器 IIR               —
    // +3	0x3FB	线路控制寄存器 LCR                                   —
    // +4	0x3FC	Modem 控制寄存器 MCR                                —
    // +5	0x3FD	线路状态寄存器 LSR                                   —
    // +6	0x3FE	Modem 状态寄存器 MSR                                —
    // +7	0x3FF	暂存寄存器 SCR                                      —

    // DLAB 是 LCR 的最高位:
    // DLAB = 0: +0/+1 是数据/中断寄存器
    // DLAB = 1: +0/+1 是波特率分频寄存器

    outb (0x3F8 + 1, 0x00);  // 先关闭串口中断 (IER = 0x00), 表示暂时不使用串口中断, 后面采用轮询方式发送
    outb (0x3F8 + 3, 0x80);  // 设置 LCR = 0x80 也就是 DLAB = 1 表示接下来设置波特率分频值
    outb (0x3F8 + 0, 0x03);  // 设置 DLL = 3
    outb (0x3F8 + 1, 0x00);  // 设置 DLM = 0
                             // 传统 UART 的波特率公式是:
                             // baud = 1.8432 MHz / (16 × divisor)
                             // 代入 divisor = 3:
                             // 1'843'200 / (16 × 3) = 38,400
                             // 所以对应: 38400 波特
                             // 对于 QEMU 串口终端, 这个值通常不是关键, 因为 QEMU 不一定真的按物理 UART 的时序模拟每一位, 但初始化过程仍然按标准方式完成

    outb (0x3F8 + 3, 0x03);  // 设置 LCR = 0x03, 表示 8-N-1
    outb (0x3F8 + 2, 0xC7);  // 设置 FCR = 0xC7 = 1100'0111
                             // - 使能 FIFO
                             // - 清除发送 FIFO
                             // - 清除接收 FIFO
                             // - 设置接收 FIFO 触发等级

    outb (0x3F8 + 4, 0x0B);  // 设置 MCR = 0x0B = 0000 1011
                             // 常见位包括:
                             // - DTR
                             // - RTS
                             // - OUT2
                             // 在传统 PC 串口电路中, OUT2 经常用于控制中断输出门控, 这里按常见初始化序列设置
}

static void serial_putc (char c) {

    // 持续读取 "线路状态寄存器 LSR" 的 bit5: THRE
    // Transmitter Holding Register Empty, 发送保持寄存器为空
    // 如果这一位为 1, 说明 UART 可以接受下一个字节
    while ((inb (0x3F8 + 5) & 0x20) == 0) {
    }

    // 将字符 c 写入 "发送保持寄存器 THR"
    outb (0x3F8 + 0, (unsigned char) c);

    // 在 QEMU 中, 这个字符最终通过 -serial stdio 输出到宿主机的终端, 完整链路是:
    // C 代码 outb(...)
    //     ↓
    // CPU 执行 OUT 指令
    //     ↓
    // QEMU 捕获端口写入
    //     ↓
    // QEMU 的 16550 UART 设备模型处理
    //     ↓
    // QEMU serial backend
    //     ↓
    // 宿主机标准输出
    //     ↓
    // 看到终端文字
}

static void serial_write (const char * text) {
    while (*text != '\0') {
        serial_putc (*text++);
    }
}

void kernel_main () {

    serial_init ();
    serial_write ("FOS stage 1: fos kernel main start\n");
    serial_write ("FOS stage 1: halt \n\0 the text will not be output");

    for (;;) {
        __asm__ volatile ("hlt");
    }
}
