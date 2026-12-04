#ifndef TCP_FUNCTIONS_H
#define TCP_FUNCTIONS_H

#include <stddef.h>

int write_all_tcp(int fd, const char* buffer, size_t size);
int read_line_tcp(int fd, char** answer);
int read_all_tcp(int fd, char* buffer, size_t size);
int tcp_connect(const char* ip, const char* port);


#endif