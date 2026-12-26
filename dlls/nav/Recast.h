// Recast.h
//
// Based on Detour/Recast (public domain)
//

#ifndef RECAST_H
#define RECAST_H

enum rcAllocHint
{
	RC_ALLOC_PERM,		// Memory will persist after a function call
	RC_ALLOC_TEMP		// Memory used temporarily within a function
};

typedef void* (rcAllocFunc)(int size, rcAllocHint hint);

void* rcAlloc(int size, rcAllocHint hint);

#endif
