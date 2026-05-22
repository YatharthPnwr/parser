CC     = gcc
CFLAGS = -Wall -g
TARGET = compiler

SRCS = main.c phase1_file_handler.c phase2_lexer.c phase3_syntax.c phase4_errors.c phase5_output.c phase_parser.c

all:
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS)

clean:
	rm -f $(TARGET)

run:
	./$(TARGET) input.py
