#include <stdint.h>

#include "exceptions.h"
#include "console.h"

void handle_unexpected_exception(uint64_t esr_el1, uint64_t elr_el1, uint64_t far_el1) {
    console_write_string("\n*** Unexpected exception ***\n");
    console_write_string("ESR_EL1: "); console_write_hex(esr_el1); console_write_char('\n');
    console_write_string("ELR_EL1: "); console_write_hex(elr_el1); console_write_char('\n');
    console_write_string("FAR_EL1: "); console_write_hex(far_el1); console_write_char('\n');
}
