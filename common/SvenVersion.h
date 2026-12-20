#ifndef SVEN_VERSION_H
#define SVEN_VERSION_H

#define SVEN_GAME_VERSION_NUMBER 526
#define SVEN_GAME_VERSION_STRING "5.26"

// ScriptedSnark: NOTE: This buildnum counts in not the same way as GoldSrc's build_number()
// Most likely it's based on latest SVN revision (basically, number of latest commit)
// TODO: generate SvenVersion.h with some script and count latest commit number?
#define SVEN_BUILD_NUMBER 7913
#define SVEN_STRINGIFY_IMPL(x) #x
#define SVEN_STRINGIFY(x) SVEN_STRINGIFY_IMPL(x)
#define SVEN_BUILD_NUMBER_STRING SVEN_STRINGIFY(SVEN_BUILD_NUMBER)
#define SVEN_BUILD_STRING SVEN_BUILD_NUMBER_STRING " (" __DATE__ " at " __TIME__ ")"

#endif
