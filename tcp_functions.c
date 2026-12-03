#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>

#include "tcp_functions.h"

int write_all_tcp(int fd, const char* buffer, size_t size){

    size_t total_sent = 0;
    ssize_t n;

    while (total_sent < size){

        n = write(fd, buffer + total_sent,
                 size - total_sent);

        if (n <= 0){
            perror("Error writing\n");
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
            perror("Error reading\n");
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