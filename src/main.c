#include <stdint.h>
#include <stdbool.h>

#include "console.h"

int main(void) {
    console_init();

    console_write_string("Echo test:\n");
    while (true) {
        char ch = console_read_char();
        console_write_char(ch);
    }
}
