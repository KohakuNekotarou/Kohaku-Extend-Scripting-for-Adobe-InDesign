//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESPythonHost - see the header.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESHost.h"
#include "KESPythonHost.h"

#include <exception>

namespace
{
	/** The host's part, or nullptr with no host. */
	IKESPythonHost* Part()
	{
		IKESHost* const host = KESHost::Get();
		return (host != nullptr) ? &host->Python() : nullptr;
	}
}

bool KESPythonHost::Begin(const IKESPythonHost::Run& run, Around& around, std::string& why)
{
	around.reset();
	IKESPythonHost* const part = Part();
	if (part == nullptr)
		return true;
	std::string words;
	try
	{
		around = part->Begin(run, words);
		if (around != nullptr)
			return true;
	}
	catch (const std::exception& error)
	{
		words = std::string("it could not be begun - ") + error.what();
	}
	catch (...)
	{
	}
	why = !words.empty() ? words : std::string("it could not be begun");
	return false;
}

bool KESPythonHost::HandsOver(long long function)
{
	IKESPythonHost* const part = Part();
	if (part == nullptr)
		return true;
	try
	{
		part->HandsOver(function);
		return true;
	}
	catch (...)
	{
		return false;
	}
}

void KESPythonHost::RequestDone()
{
	IKESPythonHost* const part = Part();
	if (part != nullptr)
		part->RequestDone();
}

bool KESPythonHost::Hears(const std::string& head, const std::string& what)
{
	IKESPythonHost* const part = Part();
	if (part == nullptr)
		return false;
	part->Hears(head, what);
	return true;
}

// End, KESPythonHost.cpp.
