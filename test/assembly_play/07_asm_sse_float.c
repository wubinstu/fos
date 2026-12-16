#include <stdio.h>

int main(void)
{
    float a = 1.5f;
    float b = 2.25f;

    /*
     * 本例演示 XMM/SSE 寄存器约束 "x"。
     *
     * "addss %1, %0"
     *   addss 是单精度浮点加法：
     *     %0 = %0 + %1
     *   AT&T 语法中源操作数在前，目的操作数在后。
     *
     * : "+x"(a)
     *   + 表示 a 既是输入又是输出。
     *   x 表示使用 XMM 寄存器，而不是 EAX/RBX 等通用寄存器。
     *
     * : "x"(b)
     *   b 作为第二个 XMM 输入。
     *
     * 浮点示例要使用浮点寄存器约束，不能继续使用 "a" 或 "r"。
     */
    __asm__ volatile (
        "addss %1, %0"
        : "+x"(a)
        : "x"(b)
    );

    printf("a + b = %.2f\n", a);
    return 0;
}
