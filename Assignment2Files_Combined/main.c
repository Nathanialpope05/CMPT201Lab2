#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "sharedInv.h"

static void usage(void){
	fprintf(stderr, "Usage: ./main -i <file> [-o <file>] [-s] [-c] [-e type] [-t N] [-u]\n");
}

int main(int argc, char *argv[]){
	int opt;
	char *inName = NULL;
	size_t n;

	opterr = 0;
	while ((opt = getopt(argc, argv, "i:o:e:t:scu")) != -1){
		if (opt == 'i'){
			inName = optarg;
		}
		else if (opt == 'u' || opt == '?'){
			usage();
			return 0;
		}
	}

	if (inName == NULL){
		usage();
		return 0;
	}

	n = strlen(inName);
	if (n > 4 && strcmp(inName + n - 4, ".log") == 0){
		packInventory(argc, argv);
	}
	else if (n > 4 && strcmp(inName + n - 4, ".bin") == 0){
		readInventory(argc, argv);
	}
	else{
		usage();
	}
	return 0;
}
