# Linux / FreeBSD (gcc ou clang).  No Windows use build_windows.bat.
CC      ?= gcc
CFLAGS  ?= -O2 -std=c11 -Wall -Wextra
LDLIBS  = -pthread

LIB = platform_thread_posix.c pt_spinlock.c

all: bench_lock test_ops

bench_lock: bench_lock.c $(LIB) platform_thread.h
	$(CC) $(CFLAGS) -o $@ bench_lock.c $(LIB) $(LDLIBS)

test_ops: test_ops.c $(LIB) platform_thread.h
	$(CC) $(CFLAGS) -o $@ test_ops.c $(LIB) $(LDLIBS)

clean:
	rm -f bench_lock test_ops

.PHONY: all clean
