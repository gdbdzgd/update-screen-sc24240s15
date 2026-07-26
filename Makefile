CC      ?= gcc
CFLAGS  = -Wall -Wextra -O2 -std=c11
LDFLAGS =

TEST_TARGET  = test_screen
TEST_SRCS    = test_screen.c uart_port.c
TEST_LIBS    =

UPD_TARGET   = screen_updater
UPD_SRCS     = screen_updater.c uart_port.c
UPD_LIBS     = -lgps

HDRS    = screen_display.h uart_port.h

.PHONY: all run up run-up clean

all: $(TEST_TARGET) $(UPD_TARGET)

$(TEST_TARGET): $(TEST_SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(TEST_SRCS) $(TEST_LIBS)

$(UPD_TARGET): $(UPD_SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(UPD_SRCS) $(UPD_LIBS)

run: $(TEST_TARGET)
	./$(TEST_TARGET) /dev/ttyUSB1 9600

run-up: $(UPD_TARGET)
	./$(UPD_TARGET) /dev/ttyUSB1 9600

clean:
	rm -f $(TEST_TARGET) $(UPD_TARGET)
