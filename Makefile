CC      = gcc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS ?= -Iinc

ifeq ($(OS),Windows_NT)
TARGET = smart_battery.exe
else
TARGET = smart_battery
endif

SRC     = src/main.c src/bsp_led.c src/bsp_key.c src/app_fsm.c
HEADERS = inc/bsp_led.h inc/bsp_key.h inc/app_fsm.h

.PHONY: all run

all: $(TARGET)

$(TARGET): $(SRC) $(HEADERS)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SRC) -o $@

run: $(TARGET)
	./$(TARGET)
