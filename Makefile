CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic

all: kanban

kanban: main.c
	$(CC) $(CFLAGS) main.c -o kanban

clean:
	rm -f kanban kanban.exe kanban_board.dat kanban_board.tmp
