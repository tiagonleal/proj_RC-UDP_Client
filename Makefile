CC = gcc
CFLAGS = -Wall -Wextra -Werror -pthread

user: user.c
	$(CC) $(CFLAGS) user.c user_functions.c tcp_server.c tcp_functions.c *.h -o user

clean:
	rm -f user