//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESHost - see the header.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESHost.h"

#include <atomic>

namespace
{
	std::atomic<IKESHost*>	gHost(nullptr);
	int							gStage = 0;		// the last moment told, 0 before the first - main thread only
}

bool KESHost::Attach(IKESHost* host)
{
	if (host == nullptr || gStage >= kStopBegins)
		return false;
	IKESHost* const attached = gHost.load();
	if (attached != nullptr)
		return attached == host;
	gHost.store(host);
	if (gStage == kStarted)
		host->At(kStarted);
	return true;
}

IKESHost* KESHost::Get()
{
	return gHost.load();
}

void KESHost::Tell(Stage stage)
{
	gStage = stage;
	IKESHost* const host = gHost.load();
	if (host != nullptr)
		host->At(stage);
	if (stage == kLast)
		gHost.store(nullptr);
}

// End, KESHost.cpp.
