CC = gcc

TARGET := gateway
SRC_DIR := src
BUILD_DIR := build

CPPFLAGS += -Iinclude -D_DEFAULT_SOURCE
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -g

SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SRCS))
DEPS := $(OBJS:.o=.d)

.DEFAULT_GOAL := all
.PHONY: all clean
.DELETE_ON_ERROR:

all: $(TARGET)

$(TARGET): $(OBJS) makefile
	$(CC) $(LDFLAGS) $(OBJS) $(LDLIBS) -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c makefile | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD_DIR):
	mkdir -p $@

clean:
	$(RM) -r -- $(BUILD_DIR)
	$(RM) -- $(TARGET)

-include $(DEPS)
