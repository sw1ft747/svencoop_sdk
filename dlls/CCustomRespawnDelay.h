#ifndef CCUSTOMRESPAWNDELAY_H
#define CCUSTOMRESPAWNDELAY_H

#include "extdll.h"

class CBaseEntity;

const float DEFAULT_RESPAWN_DELAY = -1.0f;

class CCustomRespawnDelay
{
public:
	CCustomRespawnDelay()
		: m_pszCVarName(NULL), m_flCustomRespawnTime(DEFAULT_RESPAWN_DELAY)
	{
	}

	void OnCreate(const char *cvarName);
	bool KeyValue(CBaseEntity *entity, KeyValueData *data);
	float GetRespawnTime(float defaultTime, bool useDefaultTime);
	bool ItemCanRespawn() const;

private:
	enum
	{
		NO_RESPAWN_SPAWNFLAG = 0x400
	};

	const char	*m_pszCVarName;
	float		 m_flCustomRespawnTime;
};

#endif
