#ifndef CLIENT_COMMANDS_H
#define CLIENT_COMMANDS_H

class CBaseEntity;
class CBasePlayer;
typedef struct edict_s edict_t;

void Host_Say( edict_s *sender, int teamOnly );
void Host_Say( edict_s *sender, int teamOnly, const char *message );
void Host_Say( edict_s *sender, int teamOnly, int argumentCount,
               const char **arguments, const char *command );
bool PerformDebugCommands( CBasePlayer *player );

enum PlayerCommandResult
{
	PLAYER_COMMAND_UNKNOWN,
	PLAYER_COMMAND_HANDLED,
	PLAYER_COMMAND_NO_LOG,
	PLAYER_COMMAND_RETURN
};

PlayerCommandResult PerformPlayerCommands( CBasePlayer *player, const char *command );
void LogClientCommand( CBasePlayer *player, const char *command );
bool FixPlayerStuck( edict_t *entity );
int XtraLevel( CBasePlayer *player, bool force );
void PrintEntityInfo( CBaseEntity *viewer, CBaseEntity *entity );
void PrintPlayerInfo( CBaseEntity *viewer, CBasePlayer *player );
CBaseEntity *ClientCreateEntityByClassname( CBasePlayer *player, const char *className, bool ally, float scale );

#endif
