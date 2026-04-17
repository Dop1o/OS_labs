CC = gcc
CFLAGS = -Wall -Wextra -std=c99
TARGET = driver

all: $(TARGET)

$(TARGET): driver.c
	$(CC) $(CFLAGS) -o $(TARGET) driver.c

clean:
	rm -f $(TARGET)

run: $(TARGET)
	./$(TARGET)