
// 注意: 本文件不参与编译, 只是写成熟悉的 C 语言的形式方便理解启动文件在做什么

#include <stdint.h>

#define MULTIBOOT_MAGIC 0x1BADB002U
#define MULTIBOOT_FLAGS 0x00000003U
#define MULTIBOOT_CHECK (-(MULTIBOOT_MAGIC + MULTIBOOT_FLAGS))

__attribute__ ((section (".multiboot"), used))
const static uint32_t multiboot_header[3] = {
    MULTIBOOT_MAGIC,
    MULTIBOOT_FLAGS,
    MULTIBOOT_CHECK,
};

// 不要初始化, 才能留在 .bss
__attribute__ ((section (".bss"), aligned (16), used)) static uint8_t cstack[16 * 1024];

void _start (void) {

    // 仅演示语法: 用寄存器约束传入栈顶地址
    // 实际启动代码中, 修改 esp 的行为不被 GCC 支持, 此处仅作展示
    uint32_t * stack_top = (uint32_t *) (cstack + sizeof (cstack));
    __asm__ volatile (
        "cli\n\t"
        "mov %0, %%esp\n\t"
        "and $-16, %%esp"
        :
        : "r"(stack_top)
        : "memory");

    extern void kernel_main (void);
    kernel_main ();

    for (;;) {
        __asm__ volatile ("hlt");
    }
}
