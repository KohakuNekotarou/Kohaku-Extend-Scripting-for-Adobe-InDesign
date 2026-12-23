//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESUIEntry.cpp - the entry point of Kohaku Extend Scripting's UI half, in place of the SDK's SDKPlugInEntrypoint.cpp: it looks first whether InDesign has
//  its plug-ins mixed up (KESMixedUp.h).
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Project includes:
#include "KESBoundaryID.h"
#include "KESMixedUp.h"

static KESMixedUp::Entry gPlugIn(L"" kKESProductName);

/** InDesign calls this by its name when it loads the plug-in. */
IPlugIn* GetPlugIn()
{
	return &gPlugIn;
}

// End, KESUIEntry.cpp.
