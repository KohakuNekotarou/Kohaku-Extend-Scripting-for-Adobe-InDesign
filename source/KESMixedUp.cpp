//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESMixedUp.cpp - see the header.
//
//  A message box of Windows, not InDesign's alert, and no string of a resource: in such a start the resources are mixed up too. Its words
//  are in the language of its buttons, which is Windows' own.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"
#include "IDataBase.h"
#include "IDocumentList.h"
#include "IPlugInList.h"
#include "ISession.h"

// General includes:
#include "FileUtils.h"
#include "IDThreadingPrimitives.h"	// IsMainThreadDomain
#include "PersistUtils.h"			// GetDataBase
#include "WideString.h"

#include <windows.h>
#include <shellapi.h>
#include <string>

// Project includes:
#include "KESMixedUp.h"
#include "KESMixedUpWords.h"

#pragma comment(lib, "shell32.lib")

namespace
{

/** This is the first .pln of the process to ask: each has its own copy of this file, so the answer is kept under a name of the process. */
bool First()
{
	const std::wstring name = L"Local\\KohakuPlugInsMixedUp-" + std::to_wstring(::GetCurrentProcessId());
	const HANDLE mark = ::CreateMutexW(nullptr, FALSE, name.c_str());	// left open: the name lives as long as the process
	return mark == nullptr || ::GetLastError() != ERROR_ALREADY_EXISTS;
}

/** Where InDesign keeps the list of its plug-ins between two starts: the session's own database. */
std::wstring SavedList()
{
	IDataBase* const db = ::GetDataBase(GetExecutionContextSession());
	const IDFile* const file = (db != nil) ? db->GetSysFile() : nil;
	if (file == nil)
		return L"InDesign SavedData";
	const WideString path(FileUtils::SysFileToPMString(*file));
	int32 length = 0;
	const UTF16TextChar* const units = path.GrabUTF16Buffer(&length);
	return std::wstring(reinterpret_cast<const wchar_t*>(units), length);
}

/** InDesign has not come up yet and has no document: ending it loses nothing. */
bool Starting()
{
	ISession* const session = GetExecutionContextSession();
	InterfacePtr<const IApplication> application(session != nil ? session->QueryApplication() : nil);
	if (application == nil)
		return true;
	const IApplication::ApplicationStateType state = application->GetApplicationState();
	if (state != IApplication::kUnknown && state != IApplication::kStartingUp)
		return false;
	InterfacePtr<const IDocumentList> documents(application->QueryDocumentList());
	return documents == nil || documents->GetDocCount() == 0;
}

/** Tells the person in the name of product, and shows the file to delete if they like. Nothing is changed: that is theirs to do. */
void Tell(const wchar_t* product)
{
	const bool starting = Starting();
	const std::wstring saved = SavedList();
	const std::wstring words = KESMixedUpWords::All(PRIMARYLANGID(::GetUserDefaultUILanguage()) == LANG_JAPANESE, starting, saved);
	if (::MessageBoxW(nullptr, words.c_str(), product, MB_YESNO | MB_ICONWARNING | MB_TASKMODAL | MB_SETFOREGROUND | MB_TOPMOST) != IDYES)
		return;
	::ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + saved + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
	// At once, without InDesign's own way to quit: that would go on through the mixed-up plug-ins.
	if (starting)
		::TerminateProcess(::GetCurrentProcess(), 0);
}

}	// anonymous namespace


bool16 KESMixedUp::Entry::Load(ISession* session)
{
	const bool16 loaded = PlugIn::Load(session);
	if (IDThreading::IsMainThreadDomain() && First() && Now())
		Tell(fProduct);
	return loaded;
}


bool KESMixedUp::Now()
{
	InterfacePtr<const IPlugInList> list(GetExecutionContextSession(), IID_IPLUGINLIST);
	for (int32 n = (list != nil) ? list->GetPluginCount() : 0; n-- > 0; )
	{
		const PluginID entry = list->GetNthPlugin(n);
		const PMString& name = list->GetPluginName(entry);	// its file's, in capitals; none when a person has turned the plug-in off
		IDFile file;
		if (name.IsEmpty() || !list->GetPathName(entry, &file))
			continue;
		PMString found;
		FileUtils::GetFileName(file, found);
		// Another name alone would not do: it has to be another entry's.
		if (name.Compare(kFalse, found) != 0 && list->GetPluginID(found) != kInvalidPlugin)
			return true;
	}
	return false;
}

// End, KESMixedUp.cpp.
