
CC = gcc
CFLAGS = -Wall -std=c99

main: main.o packInv.o readInv.o
	$(CC) $(CFLAGS) -o main main.o packInv.o readInv.o 

main.o: main.c packInv.h readInv.h
	$(CC) $(CFLAGS) -c main.c

packInv.o: packInv.c packInv.h
	$(CC) $(CFLAGS) -c packInv.c

readInv.o: readInv.c readInv.h
	$(CC) $(CFLAGS) -c readInv.c

.PHONY: clean test
clean:
	rm -f *.o main

test: main
	./main -i logSample.log -o test.bin
	xxd test.bin
