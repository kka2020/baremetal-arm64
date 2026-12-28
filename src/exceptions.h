#ifndef EXCEPTIONS_H
#define EXCEPTIONS_H

#include <stdint.h>

void handle_unexpected_exception(uint64_t esr_el1, uint64_t elr_el1, uint64_t far_el1);

#endif // EXCEPTIONS_H