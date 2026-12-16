#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint32_t low = 0;
    uint32_t high = 0;

    /*
     * 本例演示一条汇编产生多个输出，使用 x86 的 RDTSC 指令。
     *
     * RDTSC 读取 CPU 的时间戳计数器：
     *   低 32 位写入 EAX
     *   高 32 位写入 EDX
     *
     * : "=a"(low), "=d"(high)
     *   =a -> EAX，结果写回 low
     *   =d -> EDX，结果写回 high
     *
     * volatile 是合理的，因为 RDTSC 不只是一个纯数学计算：
     * 它依赖执行时的 CPU 状态，重复执行可能得到不同结果。
     */
    __asm__ volatile (
        "rdtsc"
        : "=a"(low), "=d"(high)
    );

    uint64_t timestamp = ((uint64_t)high << 32) | low;
    printf("rdtsc = %" PRIu64 "\n", timestamp);
    return 0;
}
