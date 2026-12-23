//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESDoor.cpp - see the header. Compiled into both halves: the UI half's door is a boss interface, and its stamp says that
//  the interface is the one the other side was built with.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESDoor.h"
#include "KESBoundaryID.h"		// kKESVersion

// Written into the intermediate folder before each build by buildproj\KESGitStamp.targets, which also puts that folder on this
// file's include path. A build without it still compiles, and the commit reads "unknown".
#if defined(__has_include)
#if __has_include("KESGitStamp.h")
#include "KESGitStamp.h"
#endif
#endif
#ifndef KES_GIT_COMMIT
#define KES_GIT_COMMIT "unknown"
#endif

int KES_DOOR_FUNCTION()
{
	return KES_DOOR_STAMP;
}

const char* KESVersion()
{
	return kKESVersion;
}

const char* KESCommit()
{
	return KES_GIT_COMMIT;
}

// End, KESDoor.cpp.
