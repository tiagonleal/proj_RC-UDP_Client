#ifndef TCP_FUNCTIONS_H
#define TCP_FUNCTIONS_H

#include <stddef.h>
/** @brief Writes all data to a TCP socket 
 * @param fd The file descriptor of the TCP socket
 * @param buffer The buffer containing the data to be sent
 * @param size The size of the data to be sent
 * @return 0 on success, -1 on error
*/
int write_all_tcp(int fd, const char* buffer, size_t size);

/** @brief Reads a line from a TCP socket
 * @param fd The file descriptor of the TCP socket
 * @param answer The buffer to store the received line
 * @return The number of bytes read, or -1 on error
 */
int read_line_tcp(int fd, char** answer);

/** @brief Reads all data from a TCP socket
 * @param fd The file descriptor of the TCP socket
 * @param buffer The buffer to store the received data
 * @param size The size of the buffer
 * @return The number of bytes read, or -1 on error
 */
int read_all_tcp(int fd, char* buffer, size_t size);

/** @brief Establishes a TCP connection to a specified IP and port
 * @param ip The IP address to connect to
 * @param port The port number to connect to
 * @return The file descriptor of the connected socket, or -1 on error
 */
int tcp_connect(const char* ip, const char* port);


#endif