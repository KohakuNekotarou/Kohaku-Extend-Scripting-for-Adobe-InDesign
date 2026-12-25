//========================================================================================
//
//  KESQuietDoc.cpp
//
//  A document opened for this plug-in's own reading and closed again. See KESQuietDoc.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IDocFileHandler.h"
#include "IDocumentCommands.h"
#include "IDocumentUtils.h"
#include "IOpenFileCmdData.h"
#include "IRecentFileListFacade.h"

// General includes:
#include "ErrorUtils.h"
#include "FileUtils.h"
#include "Utils.h"

#include <algorithm>
#include <vector>

// Project includes:
#include "KESCmdWatch.h"			// Quiet - its commands are not the caller's script's
#include "KESDocWatch.h"			// Quiet - nor its coming and going
#include "KESQuietDoc.h"

struct KESQuietDoc::RecentKept::Was
{
	Utils<Facade::IRecentFileListFacade>	fRecent;
	std::vector<PMString>					fBefore;
	int32									fMax = 0;
	bool									fRaised = false;
	bool									fRead = false;
};

KESQuietDoc::RecentKept::RecentKept() : fWas(new Was)
{
	Was& w = *fWas;
	if (!w.fRecent.Exists() || w.fRecent->SystemPolicyProhibitsList())
		return;
	w.fMax = w.fRecent->GetFileMax();
	const int32 n = w.fRecent->GetFileCount();
	for (int32 i = 0; i < n; ++i)
	{
		const PMString* const path = w.fRecent->GetNthPathName(i);
		if (path != nil)
			w.fBefore.push_back(*path);
	}
	if (n >= w.fMax && w.fRecent->SetFileMax(w.fMax + 1) == kSuccess)
		w.fRaised = true;
	w.fRead = true;
}

KESQuietDoc::RecentKept::~RecentKept()
{
	Was& w = *fWas;
	if (w.fRead)
	{
		std::vector<IDFile> added;
		const int32 n = w.fRecent->GetFileCount();
		for (int32 i = 0; i < n; ++i)
		{
			const PMString* const path = w.fRecent->GetNthPathName(i);
			const IDFile* const file = w.fRecent->GetNthFile(i);
			if (path != nil && file != nil && std::find(w.fBefore.begin(), w.fBefore.end(), *path) == w.fBefore.end())
				added.push_back(*file);
		}
		for (size_t i = 0; i < added.size(); ++i)
			w.fRecent->RemoveFile(&added[i]);
		if (w.fRaised)
			w.fRecent->SetFileMax(w.fMax);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	}
	delete fWas;
}

ErrorCode KESQuietDoc::Open(const IDFile& file, UIDRef& doc)
{
	doc = UIDRef::gNull;
	KESDocWatch::Quiet quiet;
	Utils<IDocumentCommands> commands;
	if (!commands.Exists())
		return kFailure;
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	const ErrorCode opened = commands->Open(&doc, file, K2::kSuppressUI, IOpenFileCmdData::kOpenDefault,
											IOpenFileCmdData::kNotUseLockFile, kFalse /*showInWindow*/);
	const ErrorCode global = ErrorUtils::PMGetGlobalErrorCode();
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	if (opened == kSuccess && doc != UIDRef::gNull)
		return kSuccess;
	return opened != kSuccess ? opened : (global != kSuccess ? global : kFailure);
}

void KESQuietDoc::Close(UIDRef& doc)
{
	if (doc == UIDRef::gNull)
		return;
	KESDocWatch::Quiet quiet;
	Utils<IDocumentUtils> documentUtils;
	InterfacePtr<IDocFileHandler> handler(documentUtils.Exists() ? documentUtils->QueryDocFileHandler(doc) : nil);
	if (handler != nil && handler->CanClose(doc))
		handler->Close(doc, K2::kSuppressUI, kFalse /*allowCancel*/, IDocFileHandler::kProcess);
	doc = UIDRef::gNull;
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
}

struct KESQuietDoc::Beside::Held
{
	RecentKept				fRecent;
	std::vector<UIDRef>		fDocs;
};

KESQuietDoc::Beside::Beside() : fHeld(nil)
{
}

KESQuietDoc::Beside::~Beside()
{
	if (fHeld == nil)
		return;
	{
		GlobalErrorStatePreserver errorState;
		KESCmdWatch::Quiet quiet;
		while (!fHeld->fDocs.empty())
		{
			UIDRef last = fHeld->fDocs.back();
			fHeld->fDocs.pop_back();
			KESQuietDoc::Close(last);
		}
	}
	delete fHeld;
}

bool KESQuietDoc::Beside::Open(const IDFile& file)
{
	if (FileUtils::DoesFileExist(file) == kFalse)
		return false;
	GlobalErrorStatePreserver errorState;
	KESCmdWatch::Quiet quiet;
	if (fHeld == nil)
		fHeld = new Held;
	UIDRef doc = UIDRef::gNull;
	if (KESQuietDoc::Open(file, doc) != kSuccess)
		return false;
	fHeld->fDocs.push_back(doc);
	return true;
}

size_t KESQuietDoc::Beside::Count() const
{
	return fHeld != nil ? fHeld->fDocs.size() : 0;
}

// End, KESQuietDoc.cpp.
