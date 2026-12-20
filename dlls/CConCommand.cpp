#include "CConCommand.h"
#include "CConCommandSystem.h"

CConCommand::CConCommand(const char *name, CommandCallback_t callback, ConCommandFlags_t flags, const char *helpInfo)
	: CBaseCommand(ConCommandKind::ConCommand, name, callback, flags, helpInfo)
{
}

CConCommand::CConCommand(const char *name, ICommandCallback *callback, ConCommandFlags_t flags, const char *helpInfo)
	: CBaseCommand(ConCommandKind::ConCommand, name, callback, flags, helpInfo)
{
}

void CConCommand::Visit(CConCommandSystem &system, void *context)
{
	system.Visit(*this, context);
}
