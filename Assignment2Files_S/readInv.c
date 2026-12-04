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

