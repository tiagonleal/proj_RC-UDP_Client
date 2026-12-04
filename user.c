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
#include <signal.h>
#include <sys/select.h>
#include <errno.h>
#include <pthread.h>

#include "user_functions.h"
#include "tcp_functions.h"
#include "tcp_server.h"

struct addrinfo hints;

int udp_comms(Session *s, char* message, char* answer, size_t m_size){

    size_t lenght = strlen(message);
    ssize_t n;
    socklen_t addrlen;
    struct sockaddr_in addr;
    
    //Create a UDP socket for the current request
    int fd_udp = socket(AF_INET, SOCK_DGRAM, 0); //UDP socket
    if(fd_udp == -1){
        perror("socket");
        return -1;
    }

    //Set a 5-second receive timeout
    struct timeval tv;
    tv.tv_sec = 5;
    tv.tv_usec = 0;

    if(setsockopt(fd_udp, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) == -1){
        perror("setsockopt");
        close(fd_udp);
        return -1;
    }

    //Retry communication up to three times
    for(int attempt = 0; attempt < 3; attempt++){ //Three attempts, each with a 5 second timeout.
        n = sendto(fd_udp, message, lenght, 0, s->res->ai_addr, s->res->ai_addrlen);
        if(n == -1){
            perror("Error sending message");
            continue;
        }

        addrlen = sizeof(addr);

        n = recvfrom(fd_udp, answer, m_size - 1, 0, (struct sockaddr*)&addr, &addrlen);
        if(n == -1){
            perror("Error receiving message");
            continue;
        }

        //Null-terminate the received message
        answer[n] = '\0';

        close(fd_udp);
        return n;
    }

    perror("Error in communication");

    close(fd_udp);  
    return -1;
}

int tcp_comms(Session* s, char* message, char** answer){

    //Establish a TCP connection to the Directory Server
    int fd_tcp = tcp_connect(s->ip, s->port);

    if (fd_tcp == -1) return -1;

    if (write_all_tcp(fd_tcp, message, strlen(message)) == -1){
        close(fd_tcp);
        return -1;
    }
    
    int total_received = read_line_tcp(fd_tcp, answer);
    close(fd_tcp);
    return total_received;
}

void commands (Session *s){
    char input[256];
    char command[32];

    //Read and process user commands
    while(1){
        printf("> ");
        fflush(stdout);

        //Attempt to log out before exiting on EOF or input error
        if(fgets(input, sizeof(input), stdin) == NULL){
            if (s->logged_in) logout(s);
            break;
        }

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

        else if(strcmp(command, "get") == 0){
            char filename[128];
            if(sscanf(input, "get %127s", filename) != 1){
                printf("Invalid get command\n");
                continue;
            }
            get(s, filename);
            continue;
        }
        else printf("Invalid Command\n");
    }
}

int main(int argc, char *argv[]){

    int errcode;

    //Initialize the session structure
    Session sessao;
    memset(&sessao, 0, sizeof(sessao));

    //Prevent broken TCP connections from terminating the process
    signal(SIGPIPE, SIG_IGN);

    //Default Directory Server address and port
    sessao.ip = "tejo.tecnico.ulisboa.pt"; 
    sessao.port = "59000";

    for (int i = 1; i < argc; i++){
        if (strcmp(argv[i], "-m") == 0 && i + 1 < argc){
            if (valid_port(argv[i + 1])) strcpy(sessao.peerport, argv[i + 1]);
            else{
                printf("Invalid Peerport\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc){
            if (valid_port(argv[i + 1])) sessao.port = argv[i + 1];
            else{
                printf("Invalid Port\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc){
            sessao.ip = argv[i + 1];
            i++;
        }
        else{
            printf("Wrong arguments\nUsage: ./user -m peerport [-n DSIP] [-p DSport]\n");
            exit(1);
        }
    }

    //Ensure the mandatory peer port was provided
    if (sessao.peerport[0] == '\0'){
        printf("Missing -m peerport\n");
        exit(1); 
    }

    //Resolve the Directory Server address for UDP communication
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET; //IPv4
    hints.ai_socktype = SOCK_DGRAM; //UDP socket

    errcode = getaddrinfo(sessao.ip, sessao.port, &hints, &sessao.res);
    if (errcode != 0){
        printf("Invalid DS address\n");
        exit(1); /*error*/
    }

    //Initialize the peer TCP listening socket
    int fd_server = tcp_server_init(&sessao);
    if (fd_server == -1){
        printf("Error initializing TCP server\n");
        freeaddrinfo(sessao.res);
        exit(1);
    }

    //Create a pipe to notify the server thread when to stop
    int stop_pipe[2];
    if (pipe(stop_pipe) == -1){
        perror("pipe");
        close(fd_server);
        freeaddrinfo(sessao.res);
        exit(1);
    }

    ServerArgs args;
    args.fd_server = fd_server;
    args.fd_stop = stop_pipe[0];

    pthread_t server_thread;

    //Run the TCP server at the same time as the terminal interface
    int err = pthread_create(&server_thread, NULL, server_loop, &args);

    if (err != 0){
        printf("Error creating server thread: %s\n", strerror(err));
        close(stop_pipe[0]);
        close(stop_pipe[1]);
        close(fd_server);
        freeaddrinfo(sessao.res);
        exit(1);
    }

    print_welcome(&sessao);

    commands(&sessao);

    //Notify the server thread by closing the pipe's write end
    close(stop_pipe[1]);
    //Wait for the server thread to terminate
    pthread_join(server_thread, NULL);
    //Release remaining resources
    close(stop_pipe[0]);
    close(fd_server);

    freeaddrinfo(sessao.res);

    return 0;
}