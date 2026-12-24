#ifndef ASENTITYDEPENDENCIES_H
#define ASENTITYDEPENDENCIES_H

#include "CASDebugger.h"

class CASDocumentation;

struct ASEntityType_t
{
	const char					*description;
	const char					*name;
	CDebugger::ToStringCallback	callback;
};

extern ASEntityType_t g_ASEntityTypes[];
extern const unsigned int g_uiASEntityTypeCount;

void RegisterASEntityReferenceTypes( CASDocumentation *documentation );
void RegisterSCScriptEntityDependencies( CASDocumentation *documentation );

#endif
