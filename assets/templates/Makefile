# Makefile - strict C90 build with two modes: debug and release.
#
#   make            debug build of the tests, then run them
#   make release    release build of the tests, then run them
#   make check      debug and release builds under AddressSanitizer +
#                   UBSan, each run (release matters: the debug guard
#                   bytes in mem.c hide small overruns from ASan)
#   make valgrind   debug build run under valgrind
#   make clean
#
# Portable POSIX make: no GNU make features. Works with gcc and clang
# (CC=clang make). Other compilers: replace STD and WARN with their
# strict-ISO and maximum-warning switches (see build-and-tools.md).

.POSIX:

CC = cc
STD = -std=c90 -pedantic-errors
WARN = -Wall -Wextra -Werror -Wshadow -Wconversion -Wsign-conversion \
       -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition \
       -Wdeclaration-after-statement -Wcast-qual -Wcast-align \
       -Wwrite-strings -Wundef -Wpointer-arith -Wswitch-default \
       -Wswitch-enum -Wformat=2 -Wmissing-declarations -Wredundant-decls \
       -Wnested-externs -Wbad-function-cast -Wfloat-equal -Wvla
INC = -Isrc -Itests
DEBUG = -DBUILD_DEBUG -g -O0
RELEASE = -DBUILD_RELEASE -O2
SAN = -fsanitize=address,undefined -fno-omit-frame-pointer \
      -fno-sanitize-recover=all

SRC = src/debug.c src/mem.c src/strbuf.c
TESTS = tests/test.c tests/test_strbuf.c
BIN = run_tests

all: debug

debug:
	$(CC) $(STD) $(WARN) $(DEBUG) $(INC) -o $(BIN) $(SRC) $(TESTS)
	./$(BIN)

release:
	$(CC) $(STD) $(WARN) $(RELEASE) $(INC) -o $(BIN) $(SRC) $(TESTS)
	./$(BIN)

check:
	$(CC) $(STD) $(WARN) $(DEBUG) $(SAN) $(INC) -o $(BIN) $(SRC) $(TESTS)
	./$(BIN)
	$(CC) $(STD) $(WARN) $(RELEASE) -g $(SAN) $(INC) -o $(BIN) $(SRC) \
	  $(TESTS)
	./$(BIN)

valgrind:
	$(CC) $(STD) $(WARN) $(DEBUG) $(INC) -o $(BIN) $(SRC) $(TESTS)
	valgrind --error-exitcode=1 --leak-check=full ./$(BIN)

clean:
	rm -f $(BIN)

.PHONY: all debug release check valgrind clean
