#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include "user_functions.h"

typedef struct ServerArgs{
    int fd_server;
    int fd_stop;
} ServerArgs;

/** @brief Initializes the TCP server
 * @param s The session structure
 * @return 0 on success, -1 on error
 */
int tcp_server_init(Session* s);

/** @brief Accepts a new TCP connection
 * @param fd The file descriptor of the TCP server socket
 * @return The file descriptor of the accepted connection, or -1 on error
 */
int tcp_server_accept(int fd);

/** @brief Handles a GET request from a client
 * @param fd_client The file descriptor of the client socket
 * @return 1 on success, 0 if file not found, -1 on error
 */
int handle_get_request(int fd_client);

/** @brief Sends a file to the client
 * @param fd_client The file descriptor of the client socket
 * @param filename The name of the file to be sent
 * @return 1 on success, 0 if file not found, -1 on error
 */
int send_file(int fd_client, const char* filename);

/** @brief Thread function to handle a client connection
 * @param arg Pointer to the file descriptor of the client socket
 * @return NULL
 */
void* handle_client(void* arg);

/** @brief Thread function for the server loop
 * @param arg Pointer to ServerArgs structure
 * @return NULL
 */
void* server_loop(void* arg);

#endif