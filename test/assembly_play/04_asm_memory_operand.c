#include <stdio.h>

int main(void)
{
    int values[] = {10, 20, 30};
    int result = 0;

    /*
     * 本例演示内存操作数约束 "m"。
     *
     * "movl %1, %0"
     *   把输入操作数 %1 表示的 32 位内存内容读出来，写入输出 %0。
     *
     * : "=r"(result)
     *   result 是输出，放在某个通用寄存器中。
     *
     * : "m"(values[1])
     *   m 表示给汇编提供一个内存地址，而不是先把 values[1] 读进寄存器。
     *   GCC 最终可能把 %1 展开成类似 4(%rsp) 的地址。
     *
     * 这个例子不需要 volatile，因为结果会通过 result 返回并使用；
     * 这里保留 volatile 只是为了让所有示例的写法保持一致。
     */
    __asm__ volatile (
        "movl %1, %0"
        : "=r"(result)
        : "m"(values[1])
    );

    printf("result = %d\n", result);
    return 0;
}
