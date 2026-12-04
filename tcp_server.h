#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include "user_functions.h"

typedef struct ServerArgs{
    int fd_server;
    int fd_stop;
} ServerArgs;

int tcp_server_init(Session* s);
int tcp_server_accept(int fd);
int handle_get_request(int fd_client);
int send_file(int fd_client, const char* filename);
void* handle_client(void* arg);
void* server_loop(void* arg);

#endif