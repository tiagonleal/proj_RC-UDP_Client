#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <stddef.h>
#include <sys/socket.h>
#include <netdb.h>
#include <sys/time.h>
#include <errno.h>

#include "tcp_functions.h"

int write_all_tcp(int fd, const char* buffer, size_t size){

    size_t total_sent = 0;
    ssize_t n;

    while (total_sent < size){

        n = write(fd, buffer + total_sent,
                 size - total_sent);

        if (n <= 0){
            perror("Error writing");
            return -1;
        }

        total_sent += n;
    }

    return 0;
}

int read_line_tcp(int fd, char** answer){
    size_t capacity = 128;
    size_t total_received = 0;
    ssize_t n;

    char *buffer = malloc(capacity);

    if (buffer == NULL){
        printf("Memory allocation error\n");
        return -1;
    }

    while (1){
        if (total_received == capacity - 1){
            char *temp = realloc(buffer, capacity * 2);
            if (temp == NULL){
                printf("Memory allocation error\n");
                free(buffer);
                return -1;
            }
            buffer = temp;
            capacity *= 2;
        }

        n = read(fd, buffer + total_received, capacity - 1 - total_received);

        if (n < 0) {
            perror("Error reading");
            free(buffer);
            return -1;

        } else if (n == 0) {
            break;

        }

        total_received += n;

        if (memchr(buffer, '\n', total_received) != NULL){
            break;
        }
    }

    if (memchr(buffer, '\n', total_received) == NULL){
        printf("Incomplete TCP message\n");
        free(buffer);
        return -1;
    }

    buffer[total_received] = '\0';
    *answer = buffer;
    return total_received;
}

int read_all_tcp(int fd, char* buffer, size_t size){

    size_t total_received = 0;
    ssize_t n;

    while (total_received < size){

        n = read(fd, buffer + total_received,
                 size - total_received);

        if (n < 0){
            perror("Error reading");
            return -1;
        }
        else if (n == 0){
            printf("Connection closed prematurely\n");
            return -1;
        }

        total_received += n;
    }

    return 0;
}

int tcp_connect(const char* ip, const char* port){
    
    int errcode;

    int fd_tcp= socket(AF_INET, SOCK_STREAM, 0);

    if(fd_tcp == -1){
        perror("socket");
        return -1;
    }

    struct timeval tv;
    tv.tv_sec = 5;
    tv.tv_usec = 0;

    if(setsockopt(fd_tcp, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) == -1){
        perror("setsockopt");
        close(fd_tcp);
        return -1;
    }

    if(setsockopt(fd_tcp, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) == -1){
        perror("setsockopt");
        close(fd_tcp);
        return -1;
    }
    
    struct addrinfo hints_tcp, *res;

    memset(&hints_tcp, 0, sizeof hints_tcp);

    hints_tcp.ai_family = AF_INET; //IPv4
    hints_tcp.ai_socktype = SOCK_STREAM; //TCP socket

    errcode = getaddrinfo(ip, port, &hints_tcp, &res);

    if (errcode != 0){
        printf("Error\n");
        close(fd_tcp);
        return -1;
    }

    errcode = connect(fd_tcp, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);

    if (errcode == -1){
        if (errno == EINPROGRESS) printf("Connect: timeout (peer unreachable)\n");
        else perror("connect");
        close(fd_tcp);
        return -1;
    }

    return fd_tcp;
}
