#include "extdll.h"
#include "util.h"
#include "server_support.h"
#include "CASMap.h"
#include "CMap.h"

CASMap::~CASMap()
{
}

bool CASMap::HasForcedPlayerModels( void ) const
{
	return CMap::GetInstance()->HasForcedPlayerModels();
}

bool CASMap::LoadMapSkillFile( void )
{
	return CMap::GetInstance()->LoadMapSkillFile();
}

bool CASMap::LoadGlobalSkillFile( void )
{
	return CMap::GetInstance()->LoadGlobalSkillFile();
}

bool CASMap::LoadSkillFile( const CString &fileName )
{
	if ( !fileName.Length() )
		return false;

	return CMap::GetInstance()->LoadSkillFile( STRING( AllocStringLocal( fileName.Data() ) ) );
}
