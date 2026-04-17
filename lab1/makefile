CC = gcc
CFLAGS = -Wall -Wextra -std=c99
TARGET = myshell

all: $(TARGET)

$(TARGET): myshell.c
	$(CC) $(CFLAGS) -o $(TARGET) myshell.c

clean:
	rm -f $(TARGET)

run: $(TARGET)
	./$(TARGET)