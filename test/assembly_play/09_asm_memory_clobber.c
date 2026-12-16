#include <stdio.h>

int main(void)
{
    int value = 41;

    /*
     * 本例演示 memory clobber，它通常作为“编译器屏障”使用。
     *
     * 汇编模板是空字符串，所以 CPU 不会执行任何指令。
     * 但 "memory" 会告诉 GCC：这段汇编可能读取或修改任意内存。
     *
     * 效果不是让 CPU 暂停，而是限制编译器优化，例如：
     *   - 不随意丢弃它认为无用的内存读写；
     *   - 不随意跨过屏障移动内存访问；
     *   - 不假设内存中的值保持不变。
     *
     * 注意：memory clobber 是编译器屏障，不等同于 CPU 硬件内存屏障。
     * 硬件屏障通常需要 mfence、lfence、sfence 等指令。
     */
    __asm__ volatile (
        ""
        :
        :
        : "memory"
    );

    value += 1;
    printf("value = %d\n", value);
    return 0;
}
