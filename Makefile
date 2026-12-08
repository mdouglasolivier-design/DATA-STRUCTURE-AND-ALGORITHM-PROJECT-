CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -O2 -g
T1      := task1_moisture
T2      := task2_converter
INC     := -Icommon
GTK_CFLAGS := $(shell pkg-config --cflags gtk+-3.0 2>/dev/null)
GTK_LIBS   := $(shell pkg-config --libs gtk+-3.0 2>/dev/null)

all: cli gui
cli: moisture_cli converter_cli
gui: moisture_gui converter_gui

moisture_cli: $(T1)/moisture_cli.c $(T1)/ast.c $(T1)/ast.h common/strbuf.h
	$(CC) $(CFLAGS) $(INC) -o $@ $(T1)/moisture_cli.c $(T1)/ast.c -lm
moisture_gui: $(T1)/moisture_gui.c $(T1)/ast.c $(T1)/ast.h common/strbuf.h
	$(CC) $(CFLAGS) $(INC) $(GTK_CFLAGS) -o $@ $(T1)/moisture_gui.c $(T1)/ast.c $(GTK_LIBS) -lm

converter_cli: $(T2)/converter_cli.c $(T2)/expr.c $(T2)/stack.c $(T2)/expr.h $(T2)/stack.h common/strbuf.h
	$(CC) $(CFLAGS) $(INC) -o $@ $(T2)/converter_cli.c $(T2)/expr.c $(T2)/stack.c -lm
converter_gui: $(T2)/converter_gui.c $(T2)/expr.c $(T2)/stack.c $(T2)/expr.h $(T2)/stack.h common/strbuf.h
	$(CC) $(CFLAGS) $(INC) $(GTK_CFLAGS) -o $@ $(T2)/converter_gui.c $(T2)/expr.c $(T2)/stack.c $(GTK_LIBS) -lm

# Build with AddressSanitizer + UBSan and run both self-tests (leak/overflow check)
test:
	$(CC) -std=c11 -Wall -Wextra -g -fsanitize=address,undefined $(INC) -o moisture_cli_asan $(T1)/moisture_cli.c $(T1)/ast.c -lm
	$(CC) -std=c11 -Wall -Wextra -g -fsanitize=address,undefined $(INC) -o converter_cli_asan $(T2)/converter_cli.c $(T2)/expr.c $(T2)/stack.c -lm
	./moisture_cli_asan > /dev/null && echo "Task 1: no leaks / memory errors"
	./converter_cli_asan --selftest

clean:
	rm -f moisture_cli moisture_gui converter_cli converter_gui moisture_cli_asan converter_cli_asan
.PHONY: all cli gui test clean
