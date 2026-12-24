#include "CASServerRegistration.h"
#include "CASServerManager.h"
#include "CASDebugger.h"
#include "ASEntityDependencies.h"
#include "ASMath.h"
#include "ASEngine.h"
#include "ASDateTime.h"
#include "ASNetworkMessage.h"

void RegisterSCScriptEdict(CASDocumentation *documentation);
void RegisterSCScriptEngineFuncs(CASDocumentation *documentation);
void RegisterSCScriptModelFuncs(CASDocumentation *documentation);
void RegisterSCScriptEntities(CASDocumentation *documentation);
void RegisterSCScriptUtility(CASDocumentation *documentation);
void RegisterSCScriptGame(CASDocumentation *documentation);
void RegisterSCScriptSound(CASDocumentation *documentation);
void RegisterSCScriptEntityFuncs(CASDocumentation *documentation);
void RegisterSCScriptPlayerFuncs(CASDocumentation *documentation);
void RegisterSCScriptWeaponFuncs(CASDocumentation *documentation);
void RegisterSCScriptGlobalState(CASDocumentation *documentation);
void RegisterSCScriptAngelscript(CASDocumentation *documentation);
void RegisterSCScriptMapCycle(CASDocumentation *documentation);
void RegisterSCScriptMap(CASDocumentation *documentation);
void RegisterSCScriptPersistence(CASDocumentation *documentation);
void RegisterSCScriptPluginManager(CASDocumentation *documentation);
void RegisterSCScriptStartInventory(CASDocumentation *documentation);
void RegisterSCScriptTextMenus(CASDocumentation *documentation);
void RegisterSCScriptVote(CASDocumentation *documentation);
void RegisterSCScriptAdmin(CASDocumentation *documentation);
void RegisterSCScriptWaypointManager(CASDocumentation *documentation);
void RegisterSCScriptScriptLog(CASDocumentation *documentation);
void RegisterSCScriptCVarClasses(CASDocumentation *documentation);
void RegisterSCScriptClientSayParameters(CASDocumentation *documentation);
void RegisterSCScriptClassicMode(CASDocumentation *documentation);
void RegisterSCScriptSurvivalMode(CASDocumentation *documentation);

CASServerRegistration::CASServerRegistration()
{
}

CASServerRegistration::~CASServerRegistration()
{
}

void CASServerRegistration::RegisterToStringCallbacks(asIScriptEngine *engine)
{
	CASBaseRegistration::RegisterToStringCallbacks(engine);

	CASDebugger *debugger = CASServerManager::GetInstance()->m_pDebugger;

	for (unsigned int index = 0; index < g_uiASEntityTypeCount; index++)
	{
		debugger->RegisterToStringCallback(
		    CASServerManager::GetInstance()->GetTypeInfoByName(g_ASEntityTypes[index].name),
		    g_ASEntityTypes[index].callback);
	}
}

void CASServerRegistration::RegisterInterfaces(CASDocumentation *documentation)
{
	CASBaseRegistration::RegisterInterfaces(documentation);
	RegisterSCScriptMath(documentation);
	RegisterSCScriptEdict(documentation);
	RegisterSCScriptEntityDependencies(documentation);
	RegisterSCScriptEngineFuncs(documentation);
	RegisterSCScriptModelFuncs(documentation);
	RegisterSCScriptEntities(documentation);
	RegisterSCScriptUtility(documentation);
	RegisterSCScriptGame(documentation);
	RegisterSCScriptSound(documentation);
	RegisterSCScriptEngine(documentation);
	RegisterSCScriptEntityFuncs(documentation);
	RegisterSCScriptPlayerFuncs(documentation);
	RegisterSCScriptWeaponFuncs(documentation);
	RegisterSCScriptGlobalState(documentation);
	RegisterSCScriptAngelscript(documentation);
	RegisterSCScriptMapCycle(documentation);
	RegisterSCScriptMap(documentation);
	RegisterSCScriptPersistence(documentation);
	RegisterSCScriptPluginManager(documentation);
	RegisterSCScriptStartInventory(documentation);
	RegisterSCScriptTextMenus(documentation);
	RegisterSCScriptVote(documentation);
	RegisterSCScriptDateTime(documentation);
	RegisterSCScriptAdmin(documentation);
	RegisterSCScriptWaypointManager(documentation);
	RegisterSCScriptNetworkMessage(documentation);
	RegisterSCScriptScriptLog(documentation);
	RegisterSCScriptCVarClasses(documentation);
	RegisterSCScriptClientSayParameters(documentation);
	RegisterSCScriptClassicMode(documentation);
	RegisterSCScriptSurvivalMode(documentation);
}
