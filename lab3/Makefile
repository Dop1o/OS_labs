CC = gcc
CFLAGS = -Wall -Wextra -std=c99
TARGET = virtual

all: $(TARGET)

$(TARGET): virtual.c
	$(CC) $(CFLAGS) -o $(TARGET) virtual.c

clean:
	rm -f $(TARGET)

run: $(TARGET)
	./$(TARGET) addresses.txt