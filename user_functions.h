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
/**
 * @brief Sends a message to the server using UDP and receives a response
 * 
 * @param s Pointer to the Session structure containing server information
 * @param message The message to be sent to the server
 * @param answer Buffer to store the server's response
 * @param m_size Size of the answer buffer
 * 
 * @return int Returns 0 on success, or a negative value on error.
 */
int udp_comms(Session *s, char *message, char *answer, size_t m_size);

/**
 * @brief Sends a message to the server using TCP and receives a response
 * 
 * @param s Pointer to the Session structure containing server information
 * @param message The message to be sent to the server
 * @param answer Pointer to a char pointer that will point to the server's response
 * 
 * @return int Returns 0 on success, or a negative value on error.
 */
int tcp_comms(Session *s, char *message, char **answer);

// Validation functions
/**
 * @brief Validates if the provided argument is a valid port number
 * 
 * @param arg The argument to be validated
 * @return int Returns 1 if valid, 0 otherwise
 */
int valid_port(const char *arg);

/**
 * @brief Validates if the provided argument is a valid filename
 * 
 * @param arg The argument to be validated
 * @return int Returns 1 if valid, 0 otherwise
 */
int valid_filename(const char *filename);

// User commands
/**
 * @brief Logs in a user with the provided credentials
 * 
 * @param s Pointer to the Session structure
 * @param input The input string containing the user credentials
 */
void login(Session *s, char *input);

/**
 * @brief Logs out the currently logged-in user
 * 
 * @param s Pointer to the Session structure
 */
void logout(Session *s);

/**
 * @brief Unregisters the currently logged-in user
 * 
 * @param s Pointer to the Session structure
 */
void unregister(Session *s);

/**
 * @brief Publishes a resource to the server
 * 
 * @param s Pointer to the Session structure
 * @param input The input string containing the resource details
 */
void publish(Session *s, char *input);

/**
 * @brief Removes a resource from the server
 * 
 * @param s Pointer to the Session structure
 * @param filename The name of the resource to be removed
 */
void remove_resource(Session *s, char *filename);

/**
 * @brief Lists all of the files available to download
 * 
 * @param s Pointer to the Session structure
 */
void list(Session *s);

/**
 * @brief Displays the available versions of a file to the user
 * 
 * @param s Pointer to the Session structure
 * @param filename The name of the file for which to display versions
 */
void versions(Session *s, char *filename);

/**
 * @brief Downloads a file from the server
 * 
 * @param s Pointer to the Session structure
 * @param filename The name of the file to be downloaded
 */
void get(Session *s, char *filename);

// Auxiliary functions
/**
 * @brief Print the welcome message and available commands to the user
 * 
 * @param s Pointer to the Session structure
 */
void print_welcome(Session *s);

/**
 * @brief Auxiliary function to fetch the versions of a file from the server
 * 
 * @param s Pointer to the Session structure
 * @param filename The name of the file for which to fetch versions
 * @return char* Returns a pointer to the server's response containing the versions, or NULL on error.
 */
char* fetch_versions(Session *s, char *filename);

/**
 * @brief Auxiliary function to find the location of a file on the server
 * 
 * @param s Pointer to the Session structure
 * @param filename The name of the file to locate
 * @param uid Buffer to store the UID of the peer hosting the file
 * @param ip Buffer to store the IP address of the peer hosting the file
 * @param port Buffer to store the port number of the peer hosting the file
 * 
 * @return int Returns 0 on success, or a negative value on error.
 */
int where(Session* s, char* filename, char* uid, char* ip, char* port);

/**
 * @brief Invalidates the current session and prints an error message based on the reason
 * 
 * @param s Pointer to the Session structure
 * @param reason The reason for session invalidation (NOT_LOGGEDIN, NOT_REGISTERED, WRONG_PASSWORD)
 */
void invalidate_session(Session* s, int reason);
#endif