#include <stdbool.h>
#include "console.h"

#define BUFFER_SIZE 50

int main(void) {
    console_init();

    while (true) {
        console_write_string("Enter your line: ");

        char line_buf[BUFFER_SIZE];
        console_read_line(line_buf, sizeof(line_buf));

        console_write_string(line_buf);
        console_write_char('\n');
    }
}
