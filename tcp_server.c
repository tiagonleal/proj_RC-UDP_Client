#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/select.h>
#include <pthread.h>
#include <errno.h>

#include "user_functions.h"
#include "tcp_server.h"
#include "tcp_functions.h"

// Client threads still running; mutex + cond let server_loop wait for them on exit
static int active_clients = 0;
static pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t clients_cond = PTHREAD_COND_INITIALIZER; 

int tcp_server_init(Session* s){

    int fd = socket(AF_INET, SOCK_STREAM, 0);

    if (fd == -1){
        perror("socket");
        return -1;
    }

    int yes = 1;
    // SO_REUSEADDR: allows reusing the port right after exit (no "Address already in use")
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1){
        perror("setsockopt");
        close(fd);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));

    addr.sin_family = AF_INET;
    // Listen on all interfaces, on the -m peer port (the one sent to the DS in LIN)
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(atoi(s->peerport));

    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) == -1){
        perror("bind");
        close(fd);
        return -1;
    }

    // Up to 5 pending connections waiting for accept
    if (listen(fd, 5) == -1){
        perror("listen");
        close(fd);
        return -1;
    }

    return fd;
}

int tcp_server_accept(int fd){

    int newfd = accept(fd, NULL, NULL);

    if (newfd == -1){
        perror("accept");
        return -1;
    }

    return newfd;
}

int handle_get_request(int fd_client){
    char *buffer = NULL;
    char codigo[8];
    char filename[128];
    char extra;

    // Read the full request line up to '\n', even if it arrives in several TCP segments
    int total_received = read_line_tcp(fd_client, &buffer);
    if (total_received < 0) return -1;
    

    if (sscanf(buffer, "%7s", codigo) != 1){
        write_all_tcp(fd_client, "ERR\n", 4);
        free(buffer);
        return -1;
    }

    // Not a GET -> generic ERR (unexpected protocol message)
    if (strcmp(codigo, "GET") != 0){
        write_all_tcp(fd_client, "ERR\n", 4);
        free(buffer);
        return -1;
    }

    // Must be exactly "GET filename": missing or extra fields -> RGT ERR
    if (sscanf(buffer, "%7s %127s %c", codigo, filename, &extra) != 2){
        write_all_tcp(fd_client, "RGT ERR\n", 8);
        free(buffer);
        return -1;
    }

    // valid_filename rejects '/', so only files in the current folder can be served (no ../ paths)
    if (!valid_filename(filename)){
        write_all_tcp(fd_client, "RGT ERR\n", 8);
        free(buffer);
        return -1;
    }

    free(buffer);
    return send_file(fd_client, filename);
}

int send_file(int fd_client, const char* filename){
    int fd_file = open(filename, O_RDONLY);
    
    // File not available locally -> RGT NOK
    if (fd_file == -1){
        if (write_all_tcp(fd_client, "RGT NOK\n", 8) == -1)
            return -1;
        return 0;
    }

    struct stat file_info;
    // Only regular files up to 10 MB (protocol limit), otherwise NOK
    if (fstat(fd_file, &file_info) != 0 || !S_ISREG(file_info.st_mode) ||
            file_info.st_size > 10000000 || file_info.st_size < 0){
                close(fd_file);
                if (write_all_tcp(fd_client, "RGT NOK\n", 8) == -1) return -1;
                return 0;
    }
    off_t file_size = file_info.st_size;

    char msg[128];
    // Header "RGT OK Fsize " - Fdata follows right after the space
    snprintf(msg, sizeof(msg), "RGT OK %ld ", file_size);

    if (write_all_tcp(fd_client, msg, strlen(msg)) == -1){
        close(fd_file);
        return -1;
    }

    // Send Fdata in 4 KB chunks (binary, up to 10 MB)
    char buffer[4096];
    off_t total_sent = 0;
    ssize_t n;
    size_t to_read = sizeof(buffer);
    if (file_size < (off_t)sizeof(buffer)) to_read = (size_t)file_size;

    while (total_sent < file_size){
        n = read(fd_file, buffer, to_read);
        if (n <= 0){
            printf("Error reading\n");
            close(fd_file);
            return -1;
        }
        
        // write() may send fewer bytes than asked; write_all_tcp loops until all are sent
        if (write_all_tcp(fd_client, buffer, n) == -1){
            close(fd_file);
            return -1;
        }
        total_sent += n;
        // Last chunk: read only what's left, never past Fsize
        if (file_size - total_sent < (off_t)sizeof(buffer)){
            to_read = (size_t)(file_size - total_sent);
        }
    }
    // Final '\n' closes the RGT message (after the binary Fdata)
    if (write_all_tcp(fd_client, "\n", 1) == -1){
        close(fd_file);
        return -1;
    }

    close(fd_file);

    return 1;
}

void* handle_client(void* arg){

    int fd_client = *(int*)arg;
    free(arg);

    // Timeouts so a slow or silent peer can't block this thread (or exit) forever
    struct timeval timeout;
    timeout.tv_sec = 10; // 10 seconds timeout
    timeout.tv_usec = 0;

    if (setsockopt(fd_client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1 || 
            setsockopt(fd_client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == -1){
        perror("setsockopt");
    }

    else{
        handle_get_request(fd_client);
    }

    // Always runs: close socket and wake server_loop when the last client finishes
    close(fd_client);
    pthread_mutex_lock(&clients_mutex);
    active_clients--;
    if (active_clients == 0){
        pthread_cond_signal(&clients_cond);
    }
    pthread_mutex_unlock(&clients_mutex);

    return NULL;
}

void* server_loop(void* arg){

    ServerArgs* args = (ServerArgs*)arg;

    int fd_server = args->fd_server;
    int fd_stop = args->fd_stop;

    fd_set readfds;

    int max_fd = fd_server;
    if (fd_stop > max_fd) max_fd = fd_stop;

    int ready;

    while(1){

        FD_ZERO(&readfds);
        FD_SET(fd_server, &readfds);
        FD_SET(fd_stop, &readfds);

        // Block until a peer connects or main asks to stop (no busy waiting)
        ready = select(max_fd + 1, &readfds,
                       NULL, NULL, NULL);

        if (ready == -1){
            if (errno == EINTR) continue;
            perror("select");
            break;
        }

        // Check for shutdown signal
        if (FD_ISSET(fd_stop, &readfds)){
            break;
        }

        // Check for incoming TCP connections
        if (FD_ISSET(fd_server, &readfds)){

            int fd_client = tcp_server_accept(fd_server);

            if (fd_client != -1){

                // fd goes on the heap: a stack variable could be overwritten by the next accept before the thread reads it
                int* client_arg = malloc(sizeof(int));

                if (client_arg == NULL){
                    printf("Memory allocation error\n");
                    close(fd_client);
                }
                else{
                    *client_arg = fd_client;

                    pthread_t thread;

                    // Count the client BEFORE creating the thread, so the shutdown wait can never miss it
                    pthread_mutex_lock(&clients_mutex);
                    active_clients++;
                    pthread_mutex_unlock(&clients_mutex);
                    int err = pthread_create(&thread, NULL, handle_client, client_arg);

                    if (err != 0){
                        printf("Error creating thread: %s\n", strerror(err));
                        pthread_mutex_lock(&clients_mutex);
                        active_clients--;
                        pthread_mutex_unlock(&clients_mutex);
                        free(client_arg);
                        close(fd_client);
                    }
                    else{
                        // Detached: thread cleans itself up when done; active_clients tracks it instead of join
                        pthread_detach(thread);
                    }
                }
            }
        }
    }

    // Shutdown: wait until every client thread finishes before returning (main closes fd_server after)
    pthread_mutex_lock(&clients_mutex);
    while (active_clients > 0){
        pthread_cond_wait(&clients_cond, &clients_mutex);
    }
    pthread_mutex_unlock(&clients_mutex);

    return NULL;
}