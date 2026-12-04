/* readInv.c
 *
 * Author: <TODO: your name here>
 * Lab instructor: <TODO: Your lab instructor's name here>
 * Lecture instructor: <TODO: Your lecture instructor's name here>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "readInv.h"
#include "sharedInv.h"

static int readHeader(FILE* in, unsigned short* recordCount)
{
	unsigned char header[8];

	if (fread (header, 1, 8, in) != 8)
	{
	return 0;
	}

	if (header[0] != 'I' || header[1] != 'N' || header[2] != 'V' || header[3] != 'P')
	{
		return 0;
	}

	if (header[4] != VERSION)
	{
		return 0;
	}

	if (header[7] != 0)
	{
		return 0;
	}

	*recordCount = header[5] * 256 + header[6]; //big endian, get the record count

	return 1;

}




static int calculateTotals(Record records[], int recordCount, int* totalEvents, int* alerts, int* flagged)
{
    int i;
    unsigned char eventType;
    unsigned char runCount;

    *totalEvents = 0;
    *alerts = 0;
    *flagged = 0;

    for (i = 0; i < recordCount; i++)
    {
        eventType = records[i].event & 0x03; //in bin 00000011

        runCount = 1;

        if ((records[i].event & 0x08) != 0) //if bit 3 is turned on, for multiple events 
        {
            if (records[i].note == NULL)
            {
                return 0;
            }

            runCount = (unsigned char)records[i].note[0]; //for multiple identical records

            if (runCount == 0)
            {
                return 0;
            }
        }

        *totalEvents = *totalEvents + runCount;

        if (eventType == ALERT)
        {
            *alerts = *alerts + runCount;
        }

        if ((records[i].event & 0x04) != 0)
        {
            *flagged = *flagged + runCount;
        }
    }

    return 1;
}

struct ItemTotal
{
    char *sku;
    int quantity;
};



static int calculateNetStock(Record records[], int recordCount, struct ItemTotal items[], int* itemCount)
{

    int i;
    int j;
    int runCount;
    int amount;
    unsigned char eventType;

    *itemCount = 0; //itemCount-count of different types of SKU

    for (i = 0; i < recordCount; i++)
    {
        eventType = records[i].event & 0x03;
        if (eventType == ALERT) //do not affect 
        {
            continue;
        }

        runCount = 1;

        if ((records[i].event & 0x08) != 0) // 1000bin - run-length marker(multiple)
        {
            if (records[i].note == NULL)//there's a note at all
            {
                return 0;
            }

            runCount = (unsigned char)records[i].note[0];

            if (runCount == 0) //for collapsed events must not be 0
            {
                return 0;
            }
        }

        amount = records[i].quantity * runCount;//quantity * no of events

        if (eventType == OUT)
        {
            amount = -amount;
        }

        j = 0;

        while (j < *itemCount && strcmp(items[j].sku, records[i].sku) != 0) //different SKUs
        {
            j++;
        }

        if (j == *itemCount)
        {
            items[j].sku = malloc(strlen(records[i].sku) + 1); //for the length of sku name

            if (items[j].sku == NULL)
            {
                return 0;//if malloc didn't work
            }

            strcpy(items[j].sku, records[i].sku);//to the array

            items[j].quantity = 0;//new starting quantity

            (*itemCount)++;
        }

        items[j].quantity = items[j].quantity + amount;//update quantity 
    }

    for (i = 0; i < (*itemCount - 1); i++) //Arrange SKUs alphabetically
    {
        for (j = 0; j < (*itemCount - i - 1); j++)
        {
            if (strcmp(items[j].sku, items[j + 1].sku) > 0)
            {
                struct ItemTotal temp;
                temp = items[j];
                items[j] = items[j + 1];//switching 
                items[j + 1] = temp;
            }
        }
    }

    return 1;
}


