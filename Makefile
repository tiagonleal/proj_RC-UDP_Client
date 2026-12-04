CC = gcc
CFLAGS = -Wall -Wextra -Werror -pthread
SRCS = user.c user_functions.c tcp_server.c tcp_functions.c
HDRS = user_functions.h tcp_functions.h tcp_server.h
user: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o user

clean:
	rm -f user