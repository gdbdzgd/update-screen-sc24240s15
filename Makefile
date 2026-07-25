CC      ?= gcc
CFLAGS  = -Wall -Wextra -O2 -std=c11
TARGET  = test_screen
SRCS    = test_screen.c uart_port.c
HDRS    = screen_display.h uart_port.h

$(TARGET): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $(SRCS)

run: $(TARGET)
	./$(TARGET) /dev/ttyUSB1 9600

clean:
	rm -f $(TARGET)

.PHONY: run clean
