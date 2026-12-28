//========================================================================================
//
//  KESWriteGate.cpp
//
//  See KESWriteGate.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESHost.h"
#include "KESWriteGate.h"


namespace
{

/** The host's part, or nullptr with no host. */
IKESWriteGate* Gate()
{
	IKESHost* const host = KESHost::Get();
	return (host != nullptr) ? &host->WriteGate() : nullptr;
}

}	// anonymous namespace


bool KESWriteGate::LazyCall()
{
	IKESWriteGate* const g = Gate();
	return g != nullptr && g->LazyCall();
}

std::string KESWriteGate::BeforeWrite(IDataBase* db)
{
	IKESWriteGate* const g = Gate();
	return (g != nullptr) ? g->BeforeWrite(db) : std::string();
}

std::string KESWriteGate::BeforeWriteAnywhere()
{
	IKESWriteGate* const g = Gate();
	return (g != nullptr) ? g->BeforeWriteAnywhere() : std::string();
}

std::string KESWriteGate::BeforeMenuAction(const std::string& reference)
{
	IKESWriteGate* const g = Gate();
	return (g != nullptr) ? g->BeforeMenuAction(reference) : std::string();
}

void KESWriteGate::BeforeClose(IDataBase* db)
{
	IKESWriteGate* const g = Gate();
	if (g != nullptr)
		g->BeforeClose(db);
}

void KESWriteGate::BeforeScriptLetsGo(IDataBase* only)
{
	IKESWriteGate* const g = Gate();
	if (g != nullptr)
		g->BeforeScriptLetsGo(only);
}

bool KESWriteGate::UntouchedSinceStart(IDataBase* db)
{
	IKESWriteGate* const g = Gate();
	return g != nullptr && g->UntouchedSinceStart(db);
}

const char* KESWriteGate::OtherWayToTake()
{
	IKESWriteGate* const g = Gate();
	return (g != nullptr) ? g->OtherWayToTake() : nullptr;
}

std::string KESWriteGate::BeforeFile(const std::wstring& path)
{
	IKESWriteGate* const g = Gate();
	return (g != nullptr) ? g->BeforeFile(path) : std::string();
}

// End, KESWriteGate.cpp.
