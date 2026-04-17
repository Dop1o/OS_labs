CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pthread
LDFLAGS = -lpthread
TARGET = client

all: $(TARGET)

$(TARGET): client.c threadpool.c posixthreads.h
	$(CC) $(CFLAGS) -o $(TARGET) client.c threadpool.c $(LDFLAGS)

clean:
	rm -f $(TARGET)

run: $(TARGET)
	./$(TARGET)

# Для отладки
debug: $(TARGET)
	gdb ./$(TARGET)

# Для проверки утечек памяти (если установлен valgrind)
valgrind: $(TARGET)
	valgrind --leak-check=full ./$(TARGET)