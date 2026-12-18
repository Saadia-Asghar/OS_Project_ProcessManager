# Makefile for the Process Manager (CS311 Operating Systems)
# Written by: Zakarya Ahmad
#
#   make         build ./procman
#   make test    build module tests and run the automatic checks
#   make clean   delete everything that was built

CC      = gcc
CFLAGS  = -Wall -Wextra -g -D_DEFAULT_SOURCE -MMD -MP
LDLIBS  = -lncurses

SRCS = main.c create.c proclist.c control.c utils.c \
       ui_create.c ui_procs.c ui_control.c
OBJS = $(SRCS:.c=.o)
TESTS = test_create test_proclist test_control

all: procman

procman: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDLIBS)

test_create: test_create.o create.o control.o utils.o
	$(CC) $(CFLAGS) -o $@ $^

test_proclist: test_proclist.o proclist.o ui_procs.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

test_control: test_control.o control.o utils.o proclist.o ui_control.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

test: procman $(TESTS)
	./test_create
	python3 test_integration.py

clean:
	rm -f procman $(TESTS) *.o *.d

-include $(wildcard *.d)

.PHONY: all test clean
