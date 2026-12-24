#include "ASEntityDependencies.h"
#include "ASDebugEntities.h"
#include "CASDocumentation.h"

ASEntityType_t g_ASEntityTypes[] =
{
	{ "All entities derive from this", "CBaseEntity", SCScriptEntityToString },
	{ "All entities that can trigger with a delay derive from this", "CBaseDelay", SCScriptEntityToString },
	{ "All entities that can animate derive from this", "CBaseAnimating", SCScriptEntityToString },
	{ "All entities that can be toggled derive from this", "CBaseToggle", SCScriptEntityToString },
	{ "Player item base class", "CBasePlayerItem", SCScriptEntityToString },
	{ "Player Weapon entity base class", "CBasePlayerWeapon", SCScriptEntityToString },
	{ "Player ammo class", "CBasePlayerAmmo", SCScriptEntityToString },
	{ "Item_inventory entity class\nCollection rules -- DENY/CAN'T have rules take precedence over REQUIRE/MUST\nAll string filters can be tokenized with a semi-colon ';'", "CItemInventory", SCScriptEntityToString },
	{ "Generic item class", "CItem", SCScriptEntityToString },
	{ "Grenade class", "CGrenade", SCScriptEntityToString },
	{ "Monster entity base class", "CBaseMonster", SCScriptEntityToString },
	{ "Cinematic monster entity base class", "CCineMonster", SCScriptEntityToString },
	{ "Player entity base class", "CBasePlayer", SCScriptPlayerEntityToString },
	{ "Sprite class", "CSprite", SCScriptEntityToString },
	{ "Path track class", "CPathTrack", SCScriptEntityToString },
	{ "Beam class", "CBeam", SCScriptEntityToString },
	{ "Laser class", "CLaser", SCScriptEntityToString },
	{ "Tank base class", "CBaseTank", SCScriptEntityToString },
	{ "Path condition entity", "CPathCondition", SCScriptEntityToString },
	{ "Button entity base class", "CBaseButton", SCScriptEntityToString },
	{ "Door entity base class", "CBaseDoor", SCScriptEntityToString },
	{ "Gib class", "CGib", SCScriptEntityToString },
};

const unsigned int g_uiASEntityTypeCount = sizeof( g_ASEntityTypes ) / sizeof( g_ASEntityTypes[0] );

void RegisterASEntityReferenceTypes( CASDocumentation *documentation )
{
	for ( unsigned int i = 0; i < g_uiASEntityTypeCount; i++ )
	{
		documentation->RegisterObjectType( g_ASEntityTypes[i].description, g_ASEntityTypes[i].name,
		    0, asOBJ_REF | asOBJ_NOCOUNT );
	}
}
