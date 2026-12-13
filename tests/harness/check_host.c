/* Host back end for the harness: print with stdio. */
#include <stdio.h>

#include "check.h"

void check_out(const char *s) {
    fputs(s, stdout);
    fflush(stdout);
}
