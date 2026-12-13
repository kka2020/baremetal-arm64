#ifndef CONSOLE_H
#define CONSOLE_H

void console_init(void);
void console_write_char(char ch);
void console_write_string(const char* s);
char console_read_char(void);

#endif // CONSOLE_H
