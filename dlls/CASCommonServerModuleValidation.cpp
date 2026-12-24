#include "extdll.h"
#include "CASCommonServerModuleValidation.h"
#include "ASEntityDependencies.h"
#include "CASServerManager.h"
#include "CASModuleBuilder.h"
#include "CASLog.h"
#include "server_support.h"
#include <angelscript.h>

asITypeInfo **CASCommonServerModuleValidation::m_pEntityObjectTypes;

void CASCommonServerModuleValidation::PrepareValidator(void)
{
	m_pEntityObjectTypes = new asITypeInfo *[g_uiASEntityTypeCount];

	for (unsigned int index = 0; index < g_uiASEntityTypeCount; index++)
	{
		m_pEntityObjectTypes[index] = CASServerManager::GetInstance()->GetTypeInfoByName(g_ASEntityTypes[index].name);
		m_pEntityObjectTypes[index]->AddRef();
	}
}

void CASCommonServerModuleValidation::CleanupValidator(void)
{
	if (!m_pEntityObjectTypes)
		return;

	for (unsigned int index = 0; index < g_uiASEntityTypeCount; index++)
		m_pEntityObjectTypes[index]->Release();

	delete[] m_pEntityObjectTypes;
	m_pEntityObjectTypes = NULL;
}

bool CASCommonServerModuleValidation::CheckForEntityHandles(CASModuleBuilder *builder)
{
	asIScriptModule *module = builder->m_pModule;
	asIScriptEngine *engine = CASServerManager::GetInstance()->m_pEngine;
	unsigned int globalCount = module->GetGlobalVarCount();
	bool valid = true;

	for (unsigned int variable = 0; variable < globalCount; variable++)
	{
		const char *name;
		int typeId;

		if (module->GetGlobalVar(variable, &name, NULL, &typeId, NULL) < 0)
			continue;

		asITypeInfo *type = engine->GetTypeInfoById(typeId);

		if (!type)
			continue;

		for (unsigned int index = 0; index < g_uiASEntityTypeCount; index++)
		{
			if (type != m_pEntityObjectTypes[index])
				continue;

			char error[VALIDATION_ERROR_LENGTH];
			unsigned int length = (unsigned int) UTIL_FormatString(error, sizeof(error),
				"Can't have entity handles as global variables; variable '%s' not allowed", name);

			if (length >= sizeof(error))
			{
				CASLog::GetInstance()->Error(AS_LOG_DEFAULT,
					"CASCommonServerModuleValidation::CheckForEntityHandles: failed to format error message!\n");
			}
			else
			{
				builder->ReportValidationError(error);
			}

			valid = false;
			break;
		}
	}

	return valid;
}
