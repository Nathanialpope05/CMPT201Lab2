/* packInv.c
 *
 * Author: <TODO: your name here>
 * Lab instructor: <TODO: Your lab instructor's name here>
 * Lecture instructor: <TODO: Your lecture instructor's name here>
 */

#include <stdio.h>
#include <string.h>

#include "sharedInv.h"
#include "packInv.h"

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
