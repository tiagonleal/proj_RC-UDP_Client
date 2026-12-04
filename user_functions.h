#ifndef USER_FUNCTIONS_H
#define USER_FUNCTIONS_H

#include <stddef.h>
#include <netdb.h>

typedef struct Session {
    struct addrinfo *res;
    char peerport[16];
    char uid[7];
    char password[9];
    int logged_in;
    char *ip;
    char *port;
} Session;

// Communication functions
int udp_comms(Session *s, char *message, char *answer, size_t m_size);
int tcp_comms(Session *s, char *message, char **answer);

// Validation functions
int valid_port(const char *arg);
int valid_filename(const char *filename);

// User commands
void login(Session *s, char *input);
void logout(Session *s);
void unregister(Session *s);
void publish(Session *s, char *input);
void remove_resource(Session *s, char *filename);
void list(Session *s);
void versions(Session *s, char *filename);
void get(Session *s, char *filename);

// Auxiliary functions
void print_welcome(Session *s);
char* fetch_versions(Session *s, char *filename);
int where(Session* s, char* filename, char* uid, char* ip, char* port);

#endif