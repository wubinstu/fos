#include <stdio.h>

int main(void)
{
    int value = 40;

    /*
     * 本例演示“读写操作数”和 cc clobber。
     *
     * "addl $2, %0"
     *   把 %0 当前保存的 value 加 2，再写回 %0。
     *
     * : "+r"(value)
     *   + 表示这个操作数既作为输入，也作为输出：
     *     进入汇编时 value 已经在寄存器中，离开汇编时结果写回 value。
     *   r 表示由 GCC 选择一个可用通用寄存器，不固定为 EAX。
     *
     * : :
     *   第二个冒号后面还可以写输入列表；这里没有普通输入，所以留空。
     *   第三个冒号后面是 clobber 列表。
     *
     * "cc"
     *   addl 会修改 EFLAGS 中的状态标志，需要明确告诉 GCC 这些标志被改了。
     */
    __asm__ volatile (
        "addl $2, %0"
        : "+r"(value)
        :
        : "cc"
    );

    printf("value = %d\n", value);
    return 0;
}
