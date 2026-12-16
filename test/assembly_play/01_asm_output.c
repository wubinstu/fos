#include <stdio.h>

int main(void)
{
    int v = 456;

    /*
     * 本例只演示“输出操作数”。
     *
     * "movl $123, %0"
     *   movl：把 32 位立即数 123 写进去。
     *   %0  ：编号为 0 的操作数，由 GCC 替换成实际寄存器。
     *
     * : "=a"(v)
     *   第一个冒号后面是输出列表。
     *   =   表示这个操作数是输出，汇编执行后写回 C 变量。
     *   a   表示使用 x86 的 accumulator 寄存器；32 位操作数具体使用 EAX。
     *   (v) 表示输出结果最终保存到 C 变量 v。
     *
     * volatile 告诉 GCC 这段汇编有副作用，不要删除或随意合并它。
     */
    __asm__ volatile (
        "movl $123, %0"
        : "=a"(v)
    );

    printf("v = %d\n", v);
    return 0;
}

