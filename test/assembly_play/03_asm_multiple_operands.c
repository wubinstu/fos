#include <stdio.h>

int main(void)
{
    int a = 10;
    int b = 20;
    int sum = 0;

    /*
     * 本例演示“一个输出 + 多个输入”的操作数编号。
     *
     * "leal (%1,%2), %0"
     *   leal 计算地址表达式 (%1,%2)，也就是 %1 + %2，并把结果写入 %0。
     *   这里把它当成 32 位整数加法使用，不实际访问内存。
     *
     * 操作数编号规则：
     *   先编号输出，再编号输入。
     *     %0 -> sum（输出）
     *     %1 -> a   （输入）
     *     %2 -> b   （输入）
     *
     * : "=r"(sum)
     *   sum 是输出，由 GCC 选择通用寄存器。
     *
     * : "r"(a), "r"(b)
     *   a、b 是输入，也分别由 GCC 选择通用寄存器。
     *
     * leal 不修改 EFLAGS，因此这里不需要声明 "cc" clobber。
     */
    __asm__ volatile (
        "leal (%1,%2), %0"
        : "=r"(sum)
        : "r"(a), "r"(b)
    );

    printf("sum = %d\n", sum);
    return 0;
}
