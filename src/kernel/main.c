
static inline void outb (unsigned short port, unsigned char value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline unsigned char inb (unsigned short port) {
    unsigned char value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_init () {
    outb (0x3F8 + 1, 0x00);
    outb (0x3F8 + 3, 0x80);
    outb (0x3F8 + 0, 0x03);
    outb (0x3F8 + 1, 0x00);
    outb (0x3F8 + 3, 0x03);
    outb (0x3F8 + 2, 0xC7);
    outb (0x3F8 + 4, 0x0B);
}

static void serial_putc (char c) {
    while ((inb (0x3F8 + 5) & 0x20) == 0) {
    }

    outb (0x3F8 + 0, (unsigned char) c);
}

static void serial_write (const char * text) {
    while (*text != '\0') {
        serial_putc (*text++);
    }
}

void kernel_main () {

    const char * message = "FOS stage 1: serial output works!\n";
    serial_init ();
    serial_write (message);

    for (;;) {
        __asm__ volatile ("hlt");
    }
}
