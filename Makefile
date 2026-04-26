# Tiny-OS Makefile

CXX      ?= c++
CXXSTD   ?= -std=c++17
WARN     ?= -Wall -Wextra -Wpedantic -Wshadow
OPT      ?= -O2
DEBUG    ?=
CXXFLAGS ?= $(CXXSTD) $(WARN) $(OPT) $(DEBUG)
LDFLAGS  ?= -pthread

SRCS := \
    main.cpp \
    kernel/logger.cpp \
    kernel/task.cpp \
    kernel/scheduler.cpp \
    kernel/memory.cpp \
    kernel/interrupt.cpp \
    kernel/kernel.cpp \
    drivers/timer.cpp \
    drivers/keyboard.cpp \
    shell/shell.cpp

OBJS := $(SRCS:.cpp=.o)
DEPS := $(OBJS:.o=.d)

BIN  := tiny-os

.PHONY: all clean run debug

all: $(BIN)

$(BIN): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $@ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

debug:
	$(MAKE) DEBUG="-g -O0" all

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(OBJS) $(DEPS) $(BIN)

-include $(DEPS)
