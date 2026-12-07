/* packInv.c
 *
 * Author: Nathanial, Vidushi
 * Lab instructor: P. Mees
 * Lecture instructor: H. Saleh, Ardy
 */

#define _POSIX_C_SOURCE 200809L //makes getopt visible under -std=c99

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>

#include "sharedInv.h"
#include "packInv.h"


#define LOG_HEADER "<datetime>|<event>|<item>|<quantity>|<note>"
#define LINE_SIZE 1024
#define MAX_RUN 255
#define MAX_RECORDS 65535

typedef struct Node {
	Record rec;
	int runCount;		//1 = single event, 2-255 = collapsed run
	struct Node *next;
} Node;



static void writeHeader(FILE *fp, unsigned short record_count){
/*
Purpose: Helper function for packInventory, writes the header
Parameters: file pointer, record_count
Return: N/A
*/
        unsigned char header[8];
        header[0] = 'I';
        header[1] = 'N';
        header[2] = 'V';
        header[3] = 'P';

        header[4] = VERSION;

        header[5] = record_count >> 8;
        header[6] = record_count & 0xFF;

        header[7] = 0;

        fwrite(header, 1, 8, fp);
}


static unsigned char writeEventByte(unsigned char type, int flagged, int isRun){
/*
Purpose: builds the event byte that will go into the record
Parameters: type -> event type (0 - 3), flagged -> 0 or 1, isRun -> 0 = single event 1 = multiple events
*/
	unsigned char event = type; //bits 0-1

	if (flagged){
		event = event | 4; //setting bit #2
	}

	if (isRun){
		event = event | 8; //setting bit #3
	}
	return event;	//bits 4-7 stay 0
}


static int writeRecord(FILE* out, Record* record) //the binary file, inventory record
{
	unsigned char timeBytes[4];
	unsigned char quantity;
	unsigned char skuLength;
	unsigned char noteLength; 

	timeBytes[0] = ((record -> timestamp) >> 24); //splitting for big-endian
    timeBytes[1] = ((record -> timestamp) >> 16) & 0x000000FF;
    timeBytes[2] = ((record -> timestamp) >> 8) & 0x000000FF;
    timeBytes[3] = (record -> timestamp) & 0x000000FF;

	quantity = (unsigned char)record -> quantity;//from the Record

    skuLength = strlen(record -> sku);//length without null terminator
    //noteLength = strlen(record -> note);

	if (record -> note == NULL) 
    {
        noteLength = 0;
    }
    else 
    {
        noteLength = strlen(record -> note);
    }

    if (fwrite(timeBytes, 1, 4, out) != 4)//checks for the 4 bytes too
    {
        return 0;
    }

    if (fwrite(&(record -> event), 1, 1, out) != 1) //event byte
    {
        return 0;
    }

    if (fwrite(&quantity, 1, 1, out) != 1) 
    {
        return 0;
    }

    if (fwrite(&skuLength, 1, 1, out) != 1) 
    {
        return 0;
    }

    if (fwrite(record -> sku, 1, skuLength, out) != skuLength) //actual sku characters
    {
        return 0;
    }

    if (fwrite(&noteLength, 1, 1, out) != 1) //note length
    {
        return 0;
    }

    if (noteLength > 0) 
    {
        if (fwrite(record -> note, 1, noteLength, out) != noteLength) 
        {
            return 0;
        }
    }

    return 1;

}

/*
The next functions isLeapYear, daysInMonths and getUnixTime were provided by the university
Note: only change is they were made static
*/
static int isLeapYear(int year) {
    return year % 400 == 0 || (year % 4 == 0 && year % 100 != 0);
}
 
static int daysInMonth(int y, int m) {
    if (m == 4 || m == 6 || m == 9 || m == 11) {
        return 30;
    }
    if (m == 2) {
        return 28 + isLeapYear(y);
    }
    return 31;
}

static long long getUnixTime(int yr, int mon, int da, int hr, int min, int sec) {
 
    long long totalDays = da - 1;
    long long seconds = 0;
 
    // Calculate no. of seconds since 1970-01-01 00:00:00
    for (int y = 1970; y < yr; y++) {
        seconds += 86400LL * (365 + isLeapYear(y));
    }
 
    for (int m = 1; m < mon; m++) {
        totalDays += daysInMonth(yr, m);
    }
 
    seconds += totalDays * 86400LL + hr * 3600LL + min * 60LL + sec;
    return seconds;
}

static void printUsage(void){
/*
Purpose: Helper function for packInventory, prints the usage message
Parameters: N/A
Return: N/A
*/
	fprintf(stderr, "Usage: ./main -i <file> [-o <file>] [-s] [-c] [-e type] [-t N] [-u]\n");
}

static int convertTime(const char *text, unsigned int *timestamp){
/*
Purpose: Helper function for parseLine, checks dd/mm/yy hh:mm:ss and
         converts it to Unix seconds
Parameters: date time string, pointer to store the timestamp
Return: 1 if valid, 0 if invalid
*/
	const char *pattern = "dd/dd/dd dd:dd:dd"; //d = a digit
	int i, day, month, year, hour, min, sec;
 
	if (strlen(text) != 17){
		return 0;
	}
 
	for (i = 0; i < 17; i++){
		if (pattern[i] == 'd' ? !isdigit((unsigned char)text[i]) : text[i] != pattern[i]){
			return 0;
		}
	}
 
	sscanf(text, "%d/%d/%d %d:%d:%d", &day, &month, &year, &hour, &min, &sec);
	year += 2000;
 
	//getUnixTime assumes valid input, so check the ranges first
	if (month < 1 || month > 12 || day < 1 || day > daysInMonth(year, month)
		|| hour > 23 || min > 59 || sec > 59){
		return 0;
	}
 
	*timestamp = (unsigned int)getUnixTime(year, month, day, hour, min, sec);
	return 1;
}

static int parseEvent(char *text, unsigned char *event){
/*
Purpose: Helper function for parseLine, converts the event text (IN, OUT*, ...)
         into the event byte
Parameters: event text, pointer to store the event byte
Return: 1 if valid, 0 if unknown event
*/
	size_t len = strlen(text);
	int flagged = 0;
	int type;
 
	if (len > 0 && text[len - 1] == '*'){ //a single * means flagged for review
		flagged = 1;
		text[len - 1] = '\0';
	}
 
	if (strcmp(text, "IN") == 0){
		type = IN;
	}
	else if (strcmp(text, "OUT") == 0){
		type = OUT;
	}
	else if (strcmp(text, "ADJ") == 0){
		type = ADJ;
	}
	else if (strcmp(text, "ALERT") == 0){
		type = ALERT;
	}
	else{
		return 0;
	}
 
	*event = writeEventByte(type, flagged, 0);
	return 1;
}
 
 
static int parseLine(char *line, Record *rec){
/*
Purpose: Helper function for packInventory, validates one log line and fills
         in a Record (the '|' in line are replaced with '\0')
Parameters: the line, record to fill in
Return: 1 if valid, 0 if malformed (ignored), -1 if malloc failed
*/
	char *p1, *p2, *p3, *p4, *end;
	unsigned int timestamp;
	unsigned char event;
	long quantity;
	size_t skuLen, noteLen;
 
	p1 = strchr(line, '|');
	p2 = (p1 == NULL) ? NULL : strchr(p1 + 1, '|');
	p3 = (p2 == NULL) ? NULL : strchr(p2 + 1, '|');
	p4 = (p3 == NULL) ? NULL : strchr(p3 + 1, '|');
	if (p4 == NULL){ //wrong number of fields
		return 0;
	}
 
	*p1 = '\0';
	*p2 = '\0';
	*p3 = '\0';
	*p4 = '\0'; //the note is the rest of the line
 
	skuLen = strlen(p2 + 1);
	noteLen = strlen(p4 + 1);
	quantity = strtol(p3 + 1, &end, 10);
 
	if (!convertTime(line, &timestamp) || !parseEvent(p1 + 1, &event)
		|| skuLen < 1 || skuLen > MAX_SKU_LEN
		|| noteLen < 1 || noteLen > MAX_NOTE_LEN
		|| p3[1] == '\0' || *end != '\0'
		|| quantity < MIN_QUANTITY || quantity > MAX_QUANTITY
		|| ((event & 3) == ALERT && quantity != 0)){
		return 0;
	}
 
	rec -> sku = malloc(skuLen + 1);
	rec -> note = malloc(noteLen + 1);
	if (rec -> sku == NULL || rec -> note == NULL){
		free(rec -> sku);
		free(rec -> note);
		return -1;
	}
 
	strcpy(rec -> sku, p2 + 1);
	strcpy(rec -> note, p4 + 1);
	rec -> timestamp = timestamp;
	rec -> event = event;
	rec -> quantity = (char)quantity;
	return 1;
}
 
 
static int addNode(Node **head, Node **tail, const Record *rec){
/*
Purpose: Helper function for packInventory, appends a record to the linked list
Parameters: head pointer, tail pointer, record to add
Return: 1 on success, 0 if malloc failed
*/
	Node *node = malloc(sizeof(Node));
 
	if (node == NULL){
		return 0;
	}
 
	node -> rec = *rec;
	node -> runCount = 1;
	node -> next = NULL;
 
	if (*head == NULL){
		*head = node;
	}
	else{
		(*tail) -> next = node;
	}
	*tail = node;
	return 1;
}
 
 
static void freeNode(Node *node){
/*
Purpose: Helper function, frees a node and its strings
Parameters: the node
Return: N/A
*/
	free(node -> rec.sku);
	free(node -> rec.note);
	free(node);
}
 
 
static void freeList(Node *head){
/*
Purpose: Helper function for packInventory, frees the whole list
Parameters: head of the list
Return: N/A
*/
	Node *next;
 
	while (head != NULL){
		next = head -> next;
		freeNode(head);
		head = next;
	}
}
 
 
static Node *sortList(Node *head){
/*
Purpose: Helper function for packInventory, sorts the list by timestamp in
         ascending order (merge sort, equal timestamps keep their order)
Parameters: head of the list
Return: head of the sorted list
*/
	Node dummy;
	Node *tail = &dummy;
	Node *slow, *fast, *a, *b;
 
	if (head == NULL || head -> next == NULL){
		return head;
	}
 
	slow = head;			//split the list in half
	fast = head -> next;
	while (fast != NULL && fast -> next != NULL){
		slow = slow -> next;
		fast = fast -> next -> next;
	}
	b = slow -> next;
	slow -> next = NULL;
 
	a = sortList(head);
	b = sortList(b);
 
	while (a != NULL && b != NULL){	//merge the two halves
		if (a -> rec.timestamp <= b -> rec.timestamp){
			tail -> next = a;
			a = a -> next;
		}
		else{
			tail -> next = b;
			b = b -> next;
		}
		tail = tail -> next;
	}
	tail -> next = (a != NULL) ? a : b;
 
	return dummy.next;
}
 
 
static void collapseList(Node *head){
/*
Purpose: Helper function for packInventory, merges consecutive identical events
         (same day, event byte, quantity, SKU and note) into one node, at most
         255 per node. The node keeps the earliest timestamp of its run.
Parameters: head of the list
Return: N/A
*/
	Node *run = head;
	Node *next;
 
	while (run != NULL){
		next = run -> next;
 
		while (next != NULL && run -> runCount < MAX_RUN
			&& run -> rec.timestamp / 86400 == next -> rec.timestamp / 86400
			&& run -> rec.event == next -> rec.event
			&& run -> rec.quantity == next -> rec.quantity
			&& strcmp(run -> rec.sku, next -> rec.sku) == 0
			&& strcmp(run -> rec.note, next -> rec.note) == 0){
 
			if (next -> rec.timestamp < run -> rec.timestamp){
				run -> rec.timestamp = next -> rec.timestamp;
			}
			run -> runCount++;
			run -> next = next -> next;
			freeNode(next);
			next = run -> next;
		}
 
		run = run -> next;
	}
}
 
 
static int writeNode(FILE *out, Node *node){
/*
Purpose: Helper function for packInventory, writes one node. A collapsed node
         gets the run-length bit set and its count as the first byte of the note.
Parameters: the binary file, the node
Return: 1 on success, 0 on failure
*/
	Record temp;
	char *runNote;
	int ok;
 
	if (node -> runCount == 1){
		return writeRecord(out, &(node -> rec));
	}
 
	runNote = malloc(strlen(node -> rec.note) + 2); //count byte + note + '\0'
	if (runNote == NULL){
		return 0;
	}
	runNote[0] = (char)node -> runCount;
	strcpy(runNote + 1, node -> rec.note);
 
	temp = node -> rec;
	temp.event = node -> rec.event | 8; //set the run-length bit
	temp.note = runNote;
 
	ok = writeRecord(out, &temp);
	free(runNote);
	return ok;
}
 
 
void packInventory(int argc, char *argv[]){
/*
Purpose: Parses the command line arguments and packs the log file into a
         binary file
Parameters: argument count (argc), argument vector (argv)
Return: N/A
*/
	int opt, result, i;
	int sort = 0;
	int collapse = 0;
	int count = 0;
	int failed = 0;
	char *inName = NULL;
	char *outName = NULL;
	char line[LINE_SIZE];
	FILE *in;
	FILE *out;
	Record rec;
	Node *head = NULL;
	Node *tail = NULL;
	Node *cur;
 
	optind = 1; //getopt may already have been used by main
 
	while ((opt = getopt(argc, argv, "i:o:scu")) != -1){
		if (opt == 'i'){
			inName = optarg;
		}
		else if (opt == 'o'){
			outName = optarg;
		}
		else if (opt == 's'){
			sort = 1;
		}
		else if (opt == 'c'){
			collapse = 1;
		}
		else{ //-u, or an option that isn't allowed for a .log file
			printUsage();
			return;
		}
	}
 
	if (inName == NULL || outName == NULL || optind != argc){
		printUsage();
		return;
	}
 
	in = fopen(inName, "r");
	if (in == NULL){
		fprintf(stderr, "Couldn't open %s.\n", inName);
		return;
	}
 
	//the first line must be the header
	if (fgets(line, LINE_SIZE, in) == NULL){
		line[0] = '\0';
	}
	line[strcspn(line, "\r\n")] = '\0';
	if (strcmp(line, LOG_HEADER) != 0){
		fprintf(stderr, "Missing or malformed header in %s.\n", inName);
		fclose(in);
		return;
	}
 
	//read every line into the linked list, malformed and blank lines are ignored
	while (fgets(line, LINE_SIZE, in) != NULL){
		line[strcspn(line, "\r\n")] = '\0';
 
		result = parseLine(line, &rec);
		if (result == 1 && !addNode(&head, &tail, &rec)){
			free(rec.sku);
			free(rec.note);
			result = -1;
		}
 
		if (result < 0){
			fprintf(stderr, "Out of memory.\n");
			freeList(head);
			fclose(in);
			return;
		}
	}
	fclose(in);
 
	if (sort){
		head = sortList(head); //sort first, then collapse the sorted list
	}
 
	if (collapse){
		collapseList(head);
	}
 
	for (cur = head; cur != NULL && count < MAX_RECORDS; cur = cur -> next){
		count++; //the header can only hold 65535 records
	}
 
	out = fopen(outName, "wb");
	if (out == NULL){
		fprintf(stderr, "Couldn't open %s.\n", outName);
		freeList(head);
		return;
	}
 
	writeHeader(out, (unsigned short)count);
 
	cur = head;
	for (i = 0; i < count; i++){
		if (!writeNode(out, cur)){
			fprintf(stderr, "Write error on record %d.\n", i);
			failed = 1;
			break;
		}
		cur = cur -> next;
	}
 
	fclose(out);
 
	if (failed){
		remove(outName); //don't leave a corrupt file behind
	}
 
	freeList(head);
}



























