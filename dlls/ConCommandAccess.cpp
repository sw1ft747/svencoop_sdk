#include "extdll.h"
#include "ConCommandDefs.h"
#include "CCommand.h"
#include "AdminLevel.h"

const ConCommandExecuteResult::Type COMMAND_ACCESS_ALLOWED = (ConCommandExecuteResult::Type) 0;
const ConCommandExecuteResult::Type COMMAND_NAME_MISMATCH = (ConCommandExecuteResult::Type) 1;
const ConCommandExecuteResult::Type COMMAND_KIND_MISMATCH = (ConCommandExecuteResult::Type) 2;
const ConCommandExecuteResult::Type COMMAND_ACCESS_DENIED = (ConCommandExecuteResult::Type) 3;

ConCommandExecuteResult::Type ValidateCommandAccess(const CCommand &command, CBasePlayer *player,
	bool consoleCommand, const char *name, ConCommandKind::Type kind, ConCommandFlags_t flags)
{
	if (stricmp(name, command.Arg(0)))
		return COMMAND_NAME_MISMATCH;

	bool isConsoleKind = kind == ConCommandKind::ConCommand || kind == ConCommandKind::CVar;

	if (isConsoleKind != consoleCommand)
		return COMMAND_KIND_MISMATCH;

	if (!player)
		return COMMAND_ACCESS_ALLOWED;

	if ((flags & ConCommandFlag::AdminOnly) && AdminLevel(player) < ADMIN_YES)
		return COMMAND_ACCESS_DENIED;

	if ((flags & ConCommandFlag::Cheat) && !CheatsAllowed(player, name, false, true))
		return COMMAND_ACCESS_DENIED;

	return COMMAND_ACCESS_ALLOWED;
}
