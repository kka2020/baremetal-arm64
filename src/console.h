#ifndef CONSOLE_H
#define CONSOLE_H

#include <stddef.h>
#include <stdint.h>

void console_init(void);
void console_write_char(char ch);
void console_write_string(const char* s);
void console_write_hex(uint64_t x);
char console_read_char(void);

// Read one line from the console into buf, with simple line editing.
//
// - At most buf_size - 1 characters are stored, and buf is always NUL-terminated. If buf_size
//   is 0, returns 0 without reading any input or writing to buf.
// - Each stored character is echoed as it is typed.
// - Enter (CR, LF or CRLF, as console_read_char normalises them) ends the line. It is not
//   stored, and is echoed as "\r\n".
// - Backspace (0x7f or 0x08) removes the last stored character and echoes "\b \b" to erase it
//   on screen. On an empty line it does nothing and echoes nothing.
// - Other control characters (below 0x20) are ignored: not stored, not echoed. Arrow keys
//   send ESC [ A etc., so they leave "[A" as text; they aren't supported.
// - When the buffer is full, further characters are ignored (not stored, not echoed), but
//   Backspace and Enter still work. So the line never overflows and there is no error case.
//
// Returns the number of characters stored, not counting the NUL.
size_t console_read_line(char* buf, size_t buf_size);

#endif // CONSOLE_H
