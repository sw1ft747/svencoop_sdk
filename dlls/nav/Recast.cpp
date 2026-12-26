// Recast.cpp
//
// Based on Recast (public domain)
//

#include "Recast.h"

#include <stdlib.h>

static void *rcAllocDefault(int size, rcAllocHint)
{
	return malloc(size);
}

static rcAllocFunc* sRecastAllocFunc = rcAllocDefault;

void* rcAlloc(int size, rcAllocHint hint)
{
	return sRecastAllocFunc(size, hint);
}
