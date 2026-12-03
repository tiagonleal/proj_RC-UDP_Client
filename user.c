#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <ctype.h>
#include <sys/stat.h>

#include "user_functions.h"

struct addrinfo hints;

int udp_comms(Session *s, char* message, char* answer, size_t m_size){

    size_t lenght = strlen(message);
    ssize_t n;
    socklen_t addrlen;
    struct sockaddr_in addr;
    
    int fd_udp = socket(AF_INET, SOCK_DGRAM, 0); //UDP socket
    if(fd_udp == -1){
        perror("socket");
        return -1;
    }

    struct timeval tv;
    tv.tv_sec = 5;
    tv.tv_usec = 0;

    if(setsockopt(fd_udp, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) == -1){
        perror("setsockopt");
        close(fd_udp);
        return -1;
    }

    for(int attempt = 0; attempt < 3; attempt++){ //Three attempts, each with a 5 second timeout.
        n = sendto(fd_udp, message, lenght, 0, s->res->ai_addr, s->res->ai_addrlen);
        if(n == -1) {
            perror("Error sending message");
            continue;
        }

        addrlen = sizeof(addr);

        n = recvfrom(fd_udp, answer, m_size - 1, 0, (struct sockaddr*)&addr, &addrlen);
        if(n == -1){
            perror("Error receiving message");
            continue;
        }

        answer[n] = '\0';

        close(fd_udp);
        return n;
    }

    perror("Error in communication");

    close(fd_udp);  
    return -1;
}

int tcp_comms(Session* s, char* message, char** answer){

    int errcode;
    ssize_t n;

    int fd_tcp= socket(AF_INET, SOCK_STREAM, 0);
    struct addrinfo hints_tcp, *res;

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

    memset(&hints_tcp, 0, sizeof hints_tcp);

    hints_tcp.ai_family = AF_INET; //IPv4

    hints_tcp.ai_socktype = SOCK_STREAM; //TCP socket

    errcode = getaddrinfo(s->ip, s->port, &hints_tcp, &res);

    if (errcode != 0){
        printf("Error\n");
        close(fd_tcp);
        return -1;
    }

    errcode = connect(fd_tcp, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);

    if (errcode == -1){
        perror("connect");
        close(fd_tcp);
        return -1;
    }

    int lenght = strlen(message);

    int total_sent = 0;

    while (total_sent < lenght) {

        n = write(fd_tcp, message + total_sent, lenght - total_sent);

        if (n <= 0) {

            perror("Error writing");

            close(fd_tcp);

            return -1;

        }

        total_sent += n;

    }

    size_t capacity = 128;
    size_t total_received = 0;

    char *buffer = malloc(capacity);

    if (buffer == NULL){
        printf("Memory allocation error\n");
        close(fd_tcp);
        return -1;
    }

    while (1){
        if (total_received == capacity - 1){
            char *temp = realloc(buffer, capacity * 2);
            if (temp == NULL){
                printf("Memory allocation error\n");
                free(buffer);
                close(fd_tcp);
                return -1;
            }
            buffer = temp;
            capacity *= 2;
        }

        n = read(fd_tcp, buffer + total_received, capacity - 1 - total_received);

        if (n < 0) {
            perror("Error reading");
            free(buffer);
            close(fd_tcp);
            return -1;

        } else if (n == 0) {
            break; // Connection closed

        }

        total_received += n;

        if (memchr(buffer, '\n', total_received) != NULL){
            break;
        }
    }

    if (memchr(buffer, '\n', total_received) == NULL){
        printf("Incomplete server response\n");
        free(buffer);
        close(fd_tcp);
        return -1;
    }

    buffer[total_received] = '\0';
    *answer = buffer;

    close(fd_tcp);

    return total_received;

}

void commands (Session *s) {
    char input[256];
    char command[32];

    while(1){
        printf("> ");

        if(fgets(input, sizeof(input), stdin) == NULL) break;

        if(sscanf(input, "%31s", command) != 1) continue;

        if(strcmp(command, "login") == 0){
            login(s, input);
            continue;
        }

        else if(strcmp(command, "logout") == 0){
            logout(s);
            continue;
        }

        else if(strcmp(command, "unregister") == 0){    
            unregister(s);
            continue;
        }

        else if(strcmp(command, "remove") == 0){
            char filename[128];
            if(sscanf(input, "remove %127s", filename) != 1) {
                printf("Invalid remove command\n");
                continue;
            }
            remove_resource(s, filename);
            continue;
        }

        else if(strcmp(command, "list") == 0){
            list(s);
            continue;
        }

        else if(strcmp(command, "publish") == 0){
            publish(s, input);
            continue;
        } 

        else if(strcmp(command, "exit") == 0){ 
            if(s->logged_in) {
                printf("Logout first\n");
                continue;
            }
            else {
                printf("Exiting\n");
                break;
            }
        }
        else if(strcmp(command, "versions") == 0){
            char filename[128];
            if(sscanf(input, "versions %127s", filename) != 1) {
                printf("Invalid versions command\n");
                continue;
            }
            versions(s, filename);
            continue;
        }
        else printf("Invalid Command\n");
    }
}

int main(int argc, char *argv[]){

    int errcode;

    Session sessao;
    memset(&sessao, 0, sizeof(sessao));

    sessao.ip = "tejo.tecnico.ulisboa.pt"; 
    sessao.port = "59000"; //Default values, can be changed by user input

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            if (valid_port(argv[i + 1])) strcpy(sessao.peerport, argv[i + 1]);
            else {
                printf("Invalid Peerport\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            if (valid_port(argv[i + 1])) sessao.port = argv[i + 1];
            else {
                printf("Invalid Port\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            sessao.ip = argv[i + 1];
            i++;
        }
        else {
            printf("Wrong arguments\nUsage: ./user -m peerport [-n DSIP] [-p DSport]\n");
            exit(1);
        }
    }

    if (sessao.peerport[0] == '\0') {
        printf("Missing -m peerport\n");
        exit(1); 
    }

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET; //IPv4
    hints.ai_socktype = SOCK_DGRAM; //UDP socket

    errcode = getaddrinfo(sessao.ip, sessao.port, &hints, &sessao.res);
    if (errcode != 0) exit(1); /*error*/

    print_welcome(&sessao);

    commands(&sessao);

    freeaddrinfo(sessao.res);
}