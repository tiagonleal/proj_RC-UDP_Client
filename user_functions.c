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
#include <fcntl.h>
#include <limits.h>


#include "user_functions.h"
#include "tcp_functions.h"

enum {NOT_LOGGEDIN, NOT_REGISTERED, WRONG_PASSWORD}; // Error codes for session invalidation

int valid_chars(const char *str, int len){
    for (int i = 0; i < len; i++){
        char c = str[i];
        if (!(isalnum((unsigned char)c) || c == '-' || c == '_'))
            return 0;
    }
    return 1;
}

int valid_port(const char* arg){
    if (strlen(arg) <= 5 && strspn(arg, "0123456789") == strlen(arg)){
        int p = atoi(arg);
        if (p < 1 || p > 65535) {
            return 0;
        }
        return 1;
    }
    else{
        return 0;
    }
}

int valid_filename(const char* filename){

    if (strlen(filename) > 24){
        printf("File name too big\n");
        return 0;
    }

    const char* dot = strrchr(filename, '.');
    if (dot == NULL || dot == filename || strlen(dot + 1) != 3 || !valid_chars(filename, dot - filename)){
        printf("Invalid File Name\n");
        return 0;
    }

    for (int i = 1; i <= 3; i++){
        if (!isalnum((unsigned char)dot[i])){
            printf("Invalid File Name\n");
            return 0;
        }
    }

    return 1;
}

void invalidate_session(Session* s, int reason){
    // DS replied NLG/UNR/WRP: local session is no longer valid, so reset logged_in (allows exit)
    s->logged_in = 0;
    switch(reason){
        case NOT_LOGGEDIN:
            printf("Session expired. Log in again.\n");
            break;
        case NOT_REGISTERED:
            printf("User not registered. Log in again.\n");
            break;
        case WRONG_PASSWORD:
            printf("Wrong password. Log in again.\n");
            break;  
    }
    return;
}

void login(Session* s, char* input){

    char uid[32];
    char password[32];

    //Checks for username
    if (s->logged_in){
        printf("Error. Already logged in\n");
        return;
    }

    if(sscanf(input, "login %31s %31s", uid, password) != 2){ 
        printf("Invalid Login\n");
        return;
    }

    if(strlen(uid) != 6 || strspn(uid, "0123456789") != 6) {
        printf("Invalid user\n");
        return;
    }

    //Checks for password
    if(strlen(password) != 8) {
        printf("Invalid password\n");
        return;
    }

    int valid_psswd = 1;
    for(int i = 0; i < 8; i++) {
        if(!isalnum((unsigned char)password[i])) {
            valid_psswd = 0;
            break;
        }
    }

    if(!valid_psswd) {
        printf("Invalid password\n");
        return;
    }

    // Declare variables before sending
    char msg[128]; //Message to send to server
    char resposta[128]; //Server's answer
    int code; //Error code from the server
    char codigo[8]; //Server's response code
    char estado[8]; //Server's response status

    snprintf(msg, sizeof(msg), "LIN %s %s %s\n", uid, password, s->peerport);

    code = udp_comms(s, msg, resposta, sizeof(resposta));
    if(code < 0) return;

    if (sscanf(resposta, "%7s %7s", codigo, estado) != 2){
        printf("Protocol Error\n");
        return;
    }
    
    if(strcmp(codigo, "RLI") != 0) {
        printf("Error\n");
        return;
    }

    int success = 0;
    if(strcmp(estado, "OK") == 0){
        printf("Logged in Succesfully\n");
        success = 1;
    }
    
    else if(strcmp(estado, "REG") == 0) {
        printf("User registered\n");
        success = 1;
    }

    else if(strcmp(estado, "NOK") == 0) printf("Incorrect Password\n");

    else if(strcmp(estado, "ERR") == 0) printf("Protocol error\n");
    else printf("Unknown server response\n");


    if(success) {
        strcpy(s->uid, uid);
        strcpy(s->password, password) ;
        s->logged_in = 1;
    }
    return;

}

void logout(Session* s){
    if (!s->logged_in) {
        printf("User not logged in\n");
        return;
        }
        char resposta[128];
        char msg[128];
        int code;

        char codigo[8];
        char estado[8];
        snprintf(msg, sizeof(msg), "LOU %s %s\n", s->uid, s->password);
        code = udp_comms(s, msg, resposta, sizeof(resposta));
        if (code < 0) {
            printf("Invalid server response\n");
            return;
        }
        if (sscanf(resposta, "%7s %7s", codigo, estado) != 2){
            printf("Invalid server response\n");
            return;
        }
        if (strcmp(codigo, "RLO") != 0) {
            printf("Error\n");
            return;
        }
        if (strcmp(estado, "OK") == 0){
            printf("Logged out Succesfully\n");
            s->logged_in = 0;
        }
        else if (strcmp(estado, "NLG") == 0) invalidate_session(s, NOT_LOGGEDIN);
        else if (strcmp(estado, "UNR") == 0) invalidate_session(s,NOT_REGISTERED);
        else if (strcmp(estado, "WRP") == 0) invalidate_session(s, WRONG_PASSWORD);
        else if(strcmp(estado, "ERR") == 0) printf("Protocol error\n");
        else printf("Unknown server response\n");
}

void unregister(Session* s){
    if (!s->logged_in) {
        printf("User not logged in\n");
        return;
    }
    char resposta[128];
    char msg[128];
    int code;

    char codigo[8];
    char estado[8];

    snprintf(msg, sizeof(msg), "UNR %s %s\n", s->uid, s->password);
    code = udp_comms(s, msg, resposta, sizeof(resposta));

    if (code < 0) return;

    if (sscanf(resposta, "%7s %7s", codigo, estado) != 2){
        printf("Invalid server response\n");
        return;
    }
    if (strcmp(codigo, "RUR") != 0) {
        printf("Error\n"); 
        return;
    }
    if (strcmp(estado, "OK") == 0){
        printf("Unregistered Succesfully\n");
        s->logged_in = 0;
    }
    else if(strcmp(estado, "NOK") == 0) invalidate_session(s, NOT_LOGGEDIN);
    else if(strcmp(estado, "UNR") == 0) invalidate_session(s, NOT_REGISTERED);
    else if(strcmp(estado, "WRP") == 0) invalidate_session(s, WRONG_PASSWORD);
    else if(strcmp(estado, "ERR") == 0) printf("Protocol error\n");
    else printf("Unknown server response\n");
}

void publish(Session* s, char* input){
    if(!s->logged_in) {
        printf("User not logged in\n");
        return;
    }
    char command[32], filename[32], label[32];

    if (sscanf(input, "%31s %31s %31s", command, filename, label) != 3){
        printf("Invalid arguments\n");
        return;
    }

    if (!valid_filename(filename)){
        return;
    }

    if (!valid_chars(label, strlen(label)) || strlen(label) > 20){
        printf("Invalid Label\n");
        return;
    }
    struct stat file_info;
    
    // Check if the file exists and is a regular file, and its size is within limits
    if (stat(filename, &file_info) != 0 || !S_ISREG(file_info.st_mode) ||
            file_info.st_size > 10000000 || file_info.st_size < 0) {
        printf("File not available\n");
        return;
    }
    
    char msg[128]; //Message to send to server
    char answer[128]; //Server's answer
    int code; //Error code from the server
    char answer_code[8]; //Server's response code
    char answer_state[8]; //Server's response status
    snprintf(msg, sizeof(msg), "PUB %s %s %s %d %s\n", s->uid, s->password, filename, (int)file_info.st_size, label);
    code = udp_comms(s, msg, answer, sizeof(answer));
    if (code < 0) return;

    if (sscanf(answer, "%7s %7s", answer_code, answer_state) != 2){
        printf("Invalid server response\n");
        return;
    }

        if (strcmp(answer_code, "RPB") != 0) {
        printf("Error\n");
        return;
    }
    if (strcmp(answer_state, "OK") == 0) printf("Published Successfully\n");
    else if(strcmp(answer_state, "NOK") == 0) printf("Could not publish\n");
    else if(strcmp(answer_state, "NLG") == 0) invalidate_session(s, NOT_LOGGEDIN);
    else if(strcmp(answer_state, "UNR") == 0) invalidate_session(s, NOT_REGISTERED);
    else if(strcmp(answer_state, "WRP") == 0) invalidate_session(s, WRONG_PASSWORD);
    else if(strcmp(answer_state, "ERR") == 0) printf("Protocol error\n");
    else printf("Unknown error\n");
}

void remove_resource(Session* s, char* filename){
    if (!s->logged_in) {
        printf("User not logged in\n");
        return;
    }

    if (!valid_filename(filename)) return;
    char resposta[128];
    char msg[128];
    int code;

    char codigo[8];
    char estado[8];

    snprintf(msg, sizeof(msg), "REM %s %s %s\n", s->uid, s->password, filename);
    code = udp_comms(s, msg, resposta, sizeof(resposta));

    if (code < 0) return;
    if (sscanf(resposta, "%7s %7s", codigo, estado) != 2){
        printf("Invalid server response\n");
        return;
    }

    if (strcmp(codigo, "RRM") != 0) {
        printf("Error\n"); 
        return;
    }

    if (strcmp(estado, "OK") == 0){
        printf("Resource removed Successfully\n");
    }
    else if(strcmp(estado, "NLG") == 0) invalidate_session(s, NOT_LOGGEDIN);
    else if(strcmp(estado, "UNR") == 0) invalidate_session(s, NOT_REGISTERED);
    else if(strcmp(estado, "WRP") == 0) invalidate_session(s, WRONG_PASSWORD);
    else if(strcmp(estado, "NOK") == 0) printf("Resource not published\n");
    else if(strcmp(estado, "ERR") == 0) printf("Protocol error\n");
    else printf("Unknown server response\n");

}

void list(Session* s){
    char resposta[2048];
    char msg[128];
    int code;

    char codigo[8];
    char estado[8];

    snprintf(msg, sizeof(msg), "LST\n");
    code = udp_comms(s, msg, resposta, sizeof(resposta));

    if (code < 0) return;
    if (sscanf(resposta, "%7s %7s", codigo, estado) != 2){
        printf("Invalid server response\n");
        return;
    }

    if (strcmp(codigo, "RLS") != 0) {
        printf("Error\n"); 
        return;
    }

    if (strcmp(estado, "OK") == 0) {
        printf("\nAVAILABLE FILES\n");
        printf("+--------------------------+--------------------------+--------------------------+--------------------------+\n");

        char *token = strtok(resposta + 7, " \n"); // RLS OK são 7 caracteres   
        int col = 0;

        while (token != NULL) {

            printf("| %-24s ", token);
            col++;

            if (col == 4) {
                printf("|\n");
                col = 0;
            }

            token = strtok(NULL, " \n");
        }
        if (col != 0) {
            while (col < 4) {
                printf("| %-24s ", "");
                col++;
            }
            printf("|\n");
        }

        printf("+--------------------------+--------------------------+--------------------------+--------------------------+\n\n");
    }

    else if(strcmp(estado, "NOK") == 0) printf("No resources available\n");
    else if(strcmp(estado, "ERR") == 0) printf("Protocol error\n");
    else printf("Unknown server response\n");
}

void versions(Session* s, char* filename){
    
    
    if (!valid_filename(filename)) return;

    char *resposta = fetch_versions(s, filename);

    if (!resposta) return;


    printf("\nFILE VERSIONS: %s\n", filename);
    printf("+--------+--------------+----------------------+--------------------------+--------------+\n");
    printf("| %-6s | %-12s | %-20s | %-24s | %-12s |\n",
        "UID", "Size (bytes)", "Label", "Publication Time", "Availability");
    printf("+--------+--------------+----------------------+--------------------------+--------------+\n");

    // Skip "RVR OK " (7 chars)
    char *uid = strtok(resposta + 7, " \n");

    while (uid != NULL) {

        char *size = strtok(NULL, " \n");
        char *label = strtok(NULL, " \n");
        char *publication_time = strtok(NULL, " \n");
        char *availability = strtok(NULL, " \n");

        if (size == NULL || label == NULL ||
            publication_time == NULL || availability == NULL) {
            printf("Incomplete server response\n");
            free(resposta);
            return;
        }

        char *status;

        if (strcmp(availability, "AVL") == 0)
            status = "Available";
        else if (strcmp(availability, "NAV") == 0)
            status = "Unavailable";
        else
            status = "Unknown";

        printf("| %-6s | %-12s | %-20s | %-24s | %-12s |\n",
            uid, size, label, publication_time, status);

        uid = strtok(NULL, " \n");
    }

    printf("+--------+--------------+----------------------+--------------------------+--------------+\n\n");

    free(resposta);
}

void get(Session* s, char* filename){
    char msg[128];
    char codigo[8];
    char estado[8];

    if (!valid_filename(filename)) return;

    char *resposta = fetch_versions(s, filename);
    if (!resposta) return;

    char ip[INET_ADDRSTRLEN];
    char port[6];

    int found = 0;

    // Skip "RVR OK " (7 chars)
    char *uid = strtok(resposta + 7, " \n");

    // Iterate through the versions to find an available peer that is not the current user
    while (uid != NULL){
        char *size = strtok(NULL, " \n");
        char *label = strtok(NULL, " \n");
        char *publication_time = strtok(NULL, " \n");
        char *availability = strtok(NULL, " \n");

        if (size == NULL ||label == NULL ||
            publication_time == NULL || availability == NULL){
            printf("Incomplete server response\n");
            free(resposta);
            return;
        }

        // Ignore our own UID and peers that are not online (AVL)
        if (!(s->logged_in && strcmp(uid, s->uid) == 0) && strcmp(availability, "AVL") == 0){
            // WHR rechecks that the peer is still available and returns its IP and port
            if (where(s, filename, uid, ip, port) == 1){
                found = 1;
                break;
            }
        }
        uid = strtok(NULL, " \n");
    }

    // If not found, print message and return
    free(resposta);
    if (!found){
        printf("No peer available\n");
        return;
    }

    // If found, connect to the peer and download the file
    int fd_tcp = tcp_connect(ip, port);
    if (fd_tcp == -1) return;
    snprintf(msg, sizeof(msg), "GET %s\n", filename);
    
    if (write_all_tcp(fd_tcp, msg, strlen(msg)) == -1){
        close(fd_tcp);
        return;
    }

    // Read header byte by byte up to the third space
    char header[32];

    int lenght= 0;
    int spaces=0;
    int complete =0;
    while (lenght < 31 && spaces < 3 && read_all_tcp(fd_tcp, &header[lenght], 1) == 0){
        if (header[lenght] == ' '){
            spaces++;
            if (spaces == 3) complete = 1;
        }
        else if (header[lenght] == '\n') {
            complete = 1;
            break;
        }
        lenght++;
    }

    header[lenght] = '\0';
    char temp_file_size[10];

    //Se não completou ou recebeu algo inválido, fecha a conexão e retorna
    if (!complete){
        printf("Incomplete response\n");
        close(fd_tcp);
        return;
    }

    //Inválida 
    if (sscanf(header, "%7s %7s", codigo, estado) != 2){
        printf("Invalid response\n");
        close(fd_tcp);
        return;
    }

    //Se o código não for RGT, fecha a conexão e retorna
    else if (strcmp(codigo, "RGT") != 0){
        printf("Invalid response\n");
        close(fd_tcp);
        return;
    }

    //Se o estado for ERR, fecha a conexão e retorna
    else if (strcmp(estado, "ERR") == 0){
        printf("Protocol error\n"); 
        close(fd_tcp);
        return;
    }

    //Se o estado for NOK, fecha a conexão e retorna
    else if (strcmp(estado, "NOK") == 0) {
        printf("Resource not available\n"); 
        close(fd_tcp);
        return;
    } 
    
    // Se o estado for OK, lê o tamanho do ficheiro e continua

    else if (strcmp(estado, "OK") == 0){
        if (sscanf(header, "%7s %7s %9s", codigo, estado, temp_file_size) != 3){
            printf("Invalid response\n");
            close(fd_tcp);
            return;
        }
    }

    //Se receber outra coisa, fecha a conexão e retorna
    else{
        printf("Invalid response\n");
        close(fd_tcp);
        return;
    }

    //Fsize: at most 8 digits and 10 MB (protocol limit)

    if (strlen(temp_file_size) > 8 || strspn(temp_file_size, "0123456789") != strlen(temp_file_size)){
        printf("Invalid file size\n");
        close(fd_tcp);
        return;
    }
    
    long file_size = strtol(temp_file_size, NULL, 10);

    if (file_size > 10000000){
        printf("Invalid file size\n");
        close(fd_tcp);
        return;
    }

    char temp[64];

    // Create a temporary file name by appending ".part" to the original filename
    // so a failed transfer never leaves a corrupt file
    snprintf(temp, sizeof(temp), "%s.part", filename);



    int fd = open(temp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        perror("open");
        close(fd_tcp);
        return;
    }


    char buffer[1024];
    long left = file_size;

    while (left > 0){
        size_t reading;
        if (left < (long)sizeof(buffer)){
            reading = left;
        }
        else{
            reading = sizeof(buffer);
        }

        if (read_all_tcp(fd_tcp, buffer, reading) < 0){
            close(fd_tcp);
            close(fd);
            unlink(temp);
            return;
        }
        if (write(fd, buffer, reading) != (ssize_t)reading){
            perror("write");
            close(fd_tcp);
            close(fd);
            unlink(temp);
            return;
        }

        left-=reading;

        }
    
    char c;
    // Check for the newline character at the end of the response
    // RGT reply must end with '\n' after Fdata
    if (read_all_tcp(fd_tcp, &c, 1) == -1 || c != '\n'){
        printf("Invalid response\n");
        close(fd_tcp);
        close(fd);
        unlink(temp);
        return;
    }

    close(fd);
    close(fd_tcp);

    if (rename(temp, filename) == -1){
        perror("rename");
        unlink(temp);
        return;
    }

    char path[PATH_MAX];
    if (getcwd(path, sizeof(path)) == NULL)
        strcpy(path, ".");
    printf("File %s downloaded successfully to %s/%s (%ld bytes).\n", filename, path, filename, file_size);
}

void print_welcome(Session *s) {

    char ds_ip[INET_ADDRSTRLEN] = "Unknown";

    // Get the resolved IPv4 address
    if (s->res != NULL && s->res->ai_family == AF_INET) {
        struct sockaddr_in *addr =
            (struct sockaddr_in *)s->res->ai_addr;

        inet_ntop(AF_INET, &addr->sin_addr,
                  ds_ip, sizeof(ds_ip));
    }

    printf("\n");
    printf("==============================================================\n");
    printf("                       NetBoX CLIENT                          \n");
    printf("==============================================================\n\n");

    printf("SERVER INFORMATION\n");
    printf("DS Host: %s\n", s->ip);
    printf("DS IP: %s\n", ds_ip);
    printf("DS Port: %s\n", s->port);
    printf("Peer TCP Port: %s\n\n", s->peerport);

    printf(" AVAILABLE COMMANDS\n\n");
    printf(" %-32s  %-32s \n", "Command", "Description");
    printf("+---------------------------------+----------------------------------+\n");
    printf("| %-31s | %-32s |\n", "login <UID> <password>", "Login / Register");
    printf("| %-31s | %-32s |\n", "logout", "Logout");
    printf("| %-31s | %-32s |\n", "unregister", "Delete registration");
    printf("| %-31s | %-32s |\n", "publish <filename> <label>", "Publish a file");
    printf("| %-31s | %-32s |\n", "remove <filename>", "Remove a file");
    printf("| %-31s | %-32s |\n", "list", "List all files");
    printf("| %-31s | %-32s |\n", "versions <filename>", "View file versions");
    printf("| %-31s | %-32s |\n", "get <filename>", "Download a file");
    printf("| %-31s | %-32s |\n", "exit", "Exit application");
    printf("+---------------------------------+----------------------------------+\n\n");

}

char* fetch_versions(Session* s, char* filename){

    // VRS over TCP: reply size is unknown, so tcp_comms returns a malloc'd buffer (caller frees it)
    char *resposta = NULL;
    char msg[128];
    int code;

    char codigo[8];
    char estado[8];
    
    snprintf(msg, sizeof(msg), "VRS %s\n", filename);
    code = tcp_comms(s, msg, &resposta);

    if (code < 0){
        printf("Invalid server response\n");
        return NULL;
    }
        if (sscanf(resposta, "%7s %7s", codigo, estado) != 2){ 
        printf("Invalid server response\n");
        free(resposta);
        return NULL;
    }
    if (strcmp(codigo, "RVR") != 0) {
    printf("Error\n"); 
    free(resposta);
    return NULL;
    }

    if (strcmp(estado, "OK") == 0) return resposta;

    else if(strcmp(estado, "NOK") == 0)printf("No peer available\n");
    else if(strcmp(estado, "ERR") == 0) printf("Protocol error\n");
    else printf("Unknown server response\n");

    free(resposta);
    return NULL;
}

int where(Session* s, char* filename, char* uid, char* ip, char* port){
    char msg[128];
    char resposta[128];
    int code;

    char codigo[8];
    char estado[8];

    if (!valid_filename(filename)) return -1;

    if (strlen(uid) != 6 || strspn(uid, "0123456789") != 6){
        printf("Invalid UID\n");
        return -1;
    }

    snprintf(msg, sizeof(msg), "WHR %s %s\n", filename, uid);
    code = udp_comms(s, msg, resposta, sizeof(resposta));

    if (code < 0){
        printf("Invalid server response\n");
        return -1;
    } 

    char peer_ip[128];
    char peer_port[128];
    char extra;
    
    if (sscanf(resposta, "%7s %7s", codigo, estado) != 2){ 
        printf("Invalid server response\n");
        return -1;
    }
    if (strcmp(codigo, "RWH") != 0) {
        printf("Error\n"); 
        return -1;
    }
    if (strcmp(estado, "OK") == 0){
        if (sscanf(resposta, "%7s %7s %127s %127s %c", codigo, estado, peer_ip, peer_port, &extra) != 4){
            printf("Invalid server response\n");
            return -1;
        }
        struct in_addr addr;

        // Validate the IP address and port number
        if (inet_pton(AF_INET, peer_ip, &addr) != 1 ||
            !valid_port(peer_port)){
            printf("Invalid IP or port\n");
            return -1;
        }

        strcpy(ip, peer_ip);
        strcpy(port, peer_port);

        return 1;
    }

    else if (strcmp(estado, "NOK") == 0) {
        printf("Peer unavailable\n");
        return 0;
    }

    else if (strcmp(estado, "ERR") == 0) {
        printf("Protocol error\n");
        return -1;
    }

    else {
        printf("Unknown server response\n");
        return -1;
    }
}