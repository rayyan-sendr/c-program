CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -D_XOPEN_SOURCE=700
LDFLAGS = -lm -lpthread

SRC_DIR = src
BUILD_DIR = build
BIN_DIR = .

TARGET = $(BIN_DIR)/banking
SOURCES = $(SRC_DIR)/main.c $(SRC_DIR)/auth.c $(SRC_DIR)/storage.c $(SRC_DIR)/transactions.c $(SRC_DIR)/utils.c
HEADERS = $(SRC_DIR)/auth.h $(SRC_DIR)/storage.h $(SRC_DIR)/transactions.h $(SRC_DIR)/utils.h

OBJECTS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

all: $(TARGET)

$(TARGET): $(BUILD_DIR) $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $(TARGET)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

.PHONY: all clean run