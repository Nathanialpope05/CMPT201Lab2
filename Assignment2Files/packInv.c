/* packInv.c
 *
 * Author: Nathanial
 * Lab instructor: P. Mees
 * Lecture instructor: H. Saleh
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "sharedInv.h"
#include "packInv.h"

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

	unsigned char event = type; //bits 0-1

	if (flagged){
		event = event | 4; //setting bit #2
	}

	if (isRun){
		event = event | 8; //setting bit #3
	}
	return event;	//bits 4-7 stay 0
}
