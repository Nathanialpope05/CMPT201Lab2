
CC = gcc
CFLAGS = -Wall -std=c99

main: main.o 
	$(CC) $(CFLAGS) -o main.o packInv.o readInv.o 

main.o: main.c packInv.h readInv.h
	$(CC) $(CFLAGS) -c main.c

packInv.o: packInv.c packinv.h
	$(CC) $(CFLAGS) -c packInv.c

readInv.o: readInv.c readInv.h
	$(CC) $(CFLAGS) -c readInv.c

.PHONY: clean
	rm -f *.o main
