/* readInv.c
 *
 * Author: <TODO: your name here>
 * Lab instructor: <TODO: Your lab instructor's name here>
 * Lecture instructor: <TODO: Your lecture instructor's name here>
 */

#define _POSIX_C_SOURCE 200809L //makes getopt visible under -std=c99

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "readInv.h"
#include "sharedInv.h"

typedef struct {
	char *sku;
	long net;	//IN +, OUT -, ADJ as is
	long moved;	//IN +, OUT +, ADJ as is (used for top items)
} SkuTotal;


static void printUsage(void){
/*
Purpose: prints the usage message for the .bin side of the program
*/
	fprintf(stderr, "Usage: ./main -i <file.bin> [-o <file>] [-e type] [-t N] [-u]\n");
}

static int hasExtension(const char *name, const char *ext){
/*
Purpose: checks whether a file name ends with the given extension
Return: 1 if it does, 0 otherwise
*/
	size_t n = strlen(name), e = strlen(ext);
	return n > e && strcmp(name + n - e, ext) == 0;
}

static int parseEventType(const char *text){
/*
Purpose: converts "IN", "OUT", "ADJ", "ALERT" to the event type number
Return: 0-3 on success, -1 if unknown
*/
	if (strcmp(text, "IN") == 0)    return IN;
	if (strcmp(text, "OUT") == 0)   return OUT;
	if (strcmp(text, "ADJ") == 0)   return ADJ;
	if (strcmp(text, "ALERT") == 0) return ALERT;
	return -1;
}

static void freeRecords(Record *records, int count){
/*
Purpose: frees the strings of every record and then the array itself
*/
	int i;
	for (i = 0; i < count; i++){
		free(records[i].sku);
		free(records[i].note);
	}
	free(records);
}

static int readHeader(FILE *in, unsigned short *recordCount){
/*
Purpose: reads and validates the 8 byte header
Return: 1 if valid, 0 if invalid
*/
	unsigned char header[8];

	if (fread(header, 1, 8, in) != 8){
		return 0;
	}
	if (header[0] != 'I' || header[1] != 'N' || header[2] != 'V' || header[3] != 'P'){
		return 0;
	}
	if (header[4] != VERSION || header[7] != 0){
		return 0;
	}

	*recordCount = (unsigned short)(header[5] * 256 + header[6]); //big endian
	return 1;
}

static int readRecord(FILE *in, Record *rec){
/*
Purpose: reads one packed record. sku and note are malloc'd and null terminated.
Return: 1 on success, 0 if the file is corrupt/truncated, -1 if malloc failed
*/
	unsigned char fixed[7];	//timestamp(4) event quantity skuLen
	unsigned char noteLen;
	unsigned int skuLen;
	unsigned int minNote;

	rec -> sku = NULL;
	rec -> note = NULL;

	if (fread(fixed, 1, 7, in) != 7){
		return 0;
	}

	rec -> timestamp = ((unsigned int)fixed[0] << 24) | ((unsigned int)fixed[1] << 16)
	                 | ((unsigned int)fixed[2] << 8)  |  (unsigned int)fixed[3];
	rec -> event = fixed[4];
	rec -> quantity = (char)fixed[5];
	skuLen = fixed[6];

	if ((rec -> event & 0xF0) != 0){	//reserved bits must be zero
		return 0;
	}
	if (skuLen < 1 || skuLen > MAX_SKU_LEN){
		return 0;
	}

	rec -> sku = malloc(skuLen + 1);
	if (rec -> sku == NULL){
		return -1;
	}
	if (fread(rec -> sku, 1, skuLen, in) != skuLen){
		return 0;
	}
	rec -> sku[skuLen] = '\0';

	if (fread(&noteLen, 1, 1, in) != 1){
		return 0;
	}
	minNote = (rec -> event & 0x08) ? 2 : 1;	//a run needs the count byte plus a note
	if (noteLen < minNote){
		return 0;
	}

	rec -> note = malloc((size_t)noteLen + 1);
	if (rec -> note == NULL){
		return -1;
	}
	if (fread(rec -> note, 1, noteLen, in) != noteLen){
		return 0;
	}
	rec -> note[noteLen] = '\0';

	return 1;
}

static int loadRecords(FILE *in, unsigned short recordCount, int filter,
                       Record **records, int *count){
/*
Purpose: reads every record into a dynamically grown array (realloc).
         If filter is 0-3 only records of that event type are kept.
Return: 1 on success, 0 if the file is corrupt, -1 if out of memory
*/
	Record *array = malloc(INIT_SIZE * sizeof(Record));
	Record *bigger;
	int capacity = INIT_SIZE;
	int used = 0;
	int i, result;
	Record rec;

	if (array == NULL){
		return -1;
	}

	for (i = 0; i < recordCount; i++){
		result = readRecord(in, &rec);
		if (result != 1){
			free(rec.sku);
			free(rec.note);
			freeRecords(array, used);
			return result;
		}

		if (filter >= 0 && (rec.event & 0x03) != filter){
			free(rec.sku);
			free(rec.note);
			continue;
		}

		if (used == capacity){
			bigger = realloc(array, (size_t)capacity * 2 * sizeof(Record));
			if (bigger == NULL){
				free(rec.sku);
				free(rec.note);
				freeRecords(array, used);
				return -1;
			}
			array = bigger;
			capacity *= 2;
		}
		array[used++] = rec;
	}

	if (fgetc(in) != EOF){	//extra bytes after the last record
		freeRecords(array, used);
		return 0;
	}

	*records = array;
	*count = used;
	return 1;
}

static int calculateTotals(Record records[], int recordCount, int *totalEvents,
                           int *alerts, int *flagged){
/*
Purpose: totals the events, alerts and flagged events (runs count as their
         expanded count)
Return: 1 on success, 0 if a run record has an invalid count
*/
	int i, runCount;

	*totalEvents = 0;
	*alerts = 0;
	*flagged = 0;

	for (i = 0; i < recordCount; i++){
		runCount = 1;
		if ((records[i].event & 0x08) != 0){
			runCount = (unsigned char)records[i].note[0];
			if (runCount == 0){
				return 0;
			}
		}

		*totalEvents += runCount;
		if ((records[i].event & 0x03) == ALERT){
			*alerts += runCount;
		}
		if ((records[i].event & 0x04) != 0){
			*flagged += runCount;
		}
	}
	return 1;
}

static int compareSku(const void *a, const void *b){
	return strcmp(((const SkuTotal *)a) -> sku, ((const SkuTotal *)b) -> sku);
}

static int compareMoved(const void *a, const void *b){
	const SkuTotal *x = a, *y = b;
	if (x -> moved != y -> moved){
		return (x -> moved < y -> moved) ? 1 : -1;	//descending
	}
	return strcmp(x -> sku, y -> sku);	//ties alphabetical
}

static int buildSkuTotals(Record records[], int recordCount, SkuTotal **totals, int *skuCount){
/*
Purpose: adds up the quantity of every SKU (array grown with realloc).
         The sku pointers point into records, so records must outlive the totals.
Return: 1 on success, 0 if out of memory
*/
	SkuTotal *array = malloc(INIT_SIZE * sizeof(SkuTotal));
	SkuTotal *bigger;
	int capacity = INIT_SIZE;
	int used = 0;
	int i, j, type, runCount;
	long qty;

	if (array == NULL){
		return 0;
	}

	for (i = 0; i < recordCount; i++){
		type = records[i].event & 0x03;
		runCount = ((records[i].event & 0x08) != 0) ? (unsigned char)records[i].note[0] : 1;
		qty = (long)records[i].quantity * runCount;

		for (j = 0; j < used; j++){
			if (strcmp(array[j].sku, records[i].sku) == 0){
				break;
			}
		}

		if (j == used){	//new SKU
			if (used == capacity){
				bigger = realloc(array, (size_t)capacity * 2 * sizeof(SkuTotal));
				if (bigger == NULL){
					free(array);
					return 0;
				}
				array = bigger;
				capacity *= 2;
			}
			array[used].sku = records[i].sku;
			array[used].net = 0;
			array[used].moved = 0;
			used++;
		}

		if (type == IN){
			array[j].net += labs(qty);
			array[j].moved += labs(qty);
		}
		else if (type == OUT){
			array[j].net -= labs(qty);
			array[j].moved += labs(qty);
		}
		else if (type == ADJ){
			array[j].net += qty;
			array[j].moved += qty;
		}
	}

	*totals = array;
	*skuCount = used;
	return 1;
}

static void printReport(FILE *out, SkuTotal totals[], int skuCount, int totalEvents,
                        int alerts, int flagged, int topLimit){
/*
Purpose: prints the report. totals is sorted alphabetically for net stock and
         then by units moved for the top items.
*/
	int i, limit;

	fprintf(out, "Total events: %d\n", totalEvents);
	fprintf(out, "Alerts: %d\n", alerts);
	fprintf(out, "Flagged: %d\n", flagged);
	fprintf(out, "\n");

	fprintf(out, "Net stock:\n");
	qsort(totals, (size_t)skuCount, sizeof(SkuTotal), compareSku);
	for (i = 0; i < skuCount; i++){
		fprintf(out, "%s %ld\n", totals[i].sku, totals[i].net);
	}
	fprintf(out, "\n");

	fprintf(out, "Top items:\n");
	qsort(totals, (size_t)skuCount, sizeof(SkuTotal), compareMoved);
	limit = (topLimit >= 0 && topLimit < skuCount) ? topLimit : skuCount;
	for (i = 0; i < limit; i++){
		fprintf(out, "%s %ld\n", totals[i].sku, totals[i].moved);
	}
}

void readInventory(int argc, char *argv[]){
/*
Purpose: parses the command line, reads the binary file and prints the report
Parameters: argument count (argc), argument vector (argv)
Return: N/A
*/
	int opt, filter = -1, topLimit = -1;
	int recordCount = 0, skuCount = 0, result;
	int totalEvents, alerts, flagged;
	char *inName = NULL, *outName = NULL, *end;
	unsigned short headerCount;
	long n;
	FILE *in, *out;
	Record *records = NULL;
	SkuTotal *totals = NULL;

	optind = 1;
	opterr = 0;	//we print our own usage message

	while ((opt = getopt(argc, argv, "i:o:e:t:")) != -1){
		if (opt == 'i'){
			inName = optarg;
		}
		else if (opt == 'o'){
			outName = optarg;
		}
		else if (opt == 'e'){
			filter = parseEventType(optarg);
			if (filter < 0){
				printUsage();
				return;
			}
		}
		else if (opt == 't'){
			n = strtol(optarg, &end, 10);
			if (*optarg == '\0' || *end != '\0' || n < 0 || n > 1000000){
				printUsage();
				return;
			}
			topLimit = (int)n;
		}
		else{	//-s, -c, -u, unknown option or missing argument
			printUsage();
			return;
		}
	}

	if (inName == NULL || optind != argc || !hasExtension(inName, ".bin")){
		printUsage();
		return;
	}

	in = fopen(inName, "rb");
	if (in == NULL){
		fprintf(stderr, "Couldn't open %s.\n", inName);
		return;
	}

	if (!readHeader(in, &headerCount)){
		fprintf(stderr, "%s is corrupt: bad header.\n", inName);
		fclose(in);
		return;
	}

	result = loadRecords(in, headerCount, filter, &records, &recordCount);
	fclose(in);
	if (result == 0){
		fprintf(stderr, "%s is corrupt.\n", inName);
		return;
	}
	if (result < 0){
		fprintf(stderr, "Out of memory.\n");
		return;
	}

	if (!calculateTotals(records, recordCount, &totalEvents, &alerts, &flagged)){
		fprintf(stderr, "%s is corrupt: bad run count.\n", inName);
		freeRecords(records, recordCount);
		return;
	}

	if (!buildSkuTotals(records, recordCount, &totals, &skuCount)){
		fprintf(stderr, "Out of memory.\n");
		freeRecords(records, recordCount);
		return;
	}

	out = stdout;
	if (outName != NULL){
		out = fopen(outName, "w");
		if (out == NULL){
			fprintf(stderr, "Couldn't open %s.\n", outName);
			free(totals);
			freeRecords(records, recordCount);
			return;
		}
	}

	printReport(out, totals, skuCount, totalEvents, alerts, flagged, topLimit);

	if (out != stdout){
		fclose(out);
	}
	free(totals);
	freeRecords(records, recordCount);
}
