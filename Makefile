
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
	rm -f testing/*.bin

test: main
	./main -i testing/sample.log -o testing/sample.bin
	xxd testing/sample.bin

	./main -i testing/sample.bin

	./main -i testing/sample.log -s -o testing/sorted.bin
	xxd testing/sorted.bin

	./main -i testing/sample.log -c -o testing/collapsed.bin
	xxd testing/collapsed.bin

	./main -i testing/collapsed.bin

	./main -i testing/sample.log -s -c -o testing/sorted_collapsed.bin
	xxd testing/sorted_collapsed.bin

	./main -i testing/sample.bin -e OUT
	./main -i testing/sample.bin -e IN
	./main -i testing/sample.bin -e ALERT
