# IPK projekt 2
# Autor: Andrej Vadovsky (xvadova00)

CC=gcc
CFLAGS=-std=c11 -pedantic -Wall -Wextra -O2 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -lpthread
LDFLAGS=-lpcap

TARGET=ipk-rdt
TEST_TARGET=my_tester

SRCS=get_addr.c ipk-rdt.c parser.c create_socket.c files.c rec_send.c filling_header.c checksum.c
OBJS=$(SRCS:.c=.o)

.PHONY: all clean test NixDevShellName

all: $(TARGET)

NixDevShellName:
	@echo c

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)


%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(TEST_TARGET) *.o

test: $(TARGET) $(TEST_TARGET)
	./$(TEST_TARGET)