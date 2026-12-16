#include <stdio.h>

int main(void)
{
    int a = 10;
    int b = 20;
    int result = 0;

    /*
     * 本例演示 early-clobber 输出约束 "&"。
     *
     * "movl %1, %0\n\t"
     * "addl %2, %0"
     *   第一条指令先覆盖输出 %0；
     *   第二条指令才读取输入 %2。
     *
     * 为什么需要 "=&r"？
     *   如果 GCC 让输出 %0 和输入 %2 使用同一个寄存器，
     *   第一条 movl 就会提前破坏 b，第二条 addl 加到的就不是原来的 b。
     *
     * & 告诉 GCC：输出会在所有输入使用完之前被写入，
     * 因此输出寄存器不能与任何输入寄存器重叠。
     */
    __asm__ volatile (
        "movl %1, %0\n\t"
        "addl %2, %0"
        : "=&r"(result)
        : "r"(a), "r"(b)
        : "cc"
    );

    printf("result = %d\n", result);
    return 0;
}
