#include <stdio.h>

int main(void)
{
    int result = 0;

    /*
     * 本例演示寄存器 clobber，以及 % 的转义。
     *
     * "movl $7, %%ebx\n\t"
     * "movl %%ebx, %0"
     *   先把 7 写进 EBX，再把 EBX 复制到输出操作数 %0。
     *
     * 为什么写 %%ebx？
     *   扩展内联汇编中，%0、%1 是 GCC 的操作数占位符。
     *   如果直接写 %ebx，GCC 会尝试把它当成操作数编号。
     *   因此寄存器名前的 % 要写成 %%，表示输出一个字面量 %。
     *
     * : "=r"(result)
     *   result 是输出。
     *
     * : "ebx"
     *   告诉 GCC 这段汇编会破坏 EBX/RBX 的原值。
     *   如果 GCC 原本需要在 RBX 中保存重要数据，它会自行保存和恢复。
     */
    __asm__ volatile (
        "movl $7, %%ebx\n\t"
        "movl %%ebx, %0"
        : "=r"(result)
        :
        : "ebx"
    );

    printf("result = %d\n", result);
    return 0;
}
