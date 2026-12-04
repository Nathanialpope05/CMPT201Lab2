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
            if (records[i].note == NULL || records[i].note[0] == '\0')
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
