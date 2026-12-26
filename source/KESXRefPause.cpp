//========================================================================================
//
//  KESXRefPause.cpp - InDesign's idle check of the cross-references held back while a script runs: see KESXRefPause.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "HyperlinkID.h"			// IID_IXREFSTATUSDETECTIDLETASK
#include "IApplication.h"
#include "IDocument.h"
#include "IDocumentList.h"
#include "IIdleTask.h"
#include "IIdleTaskMgr.h"
#include "ISession.h"
#include "PersistUtils.h"			// ::GetDataBase

#include "KESXRefPause.h"

#include <set>

namespace
{
int gRuns = 0;

/** The documents whose check is held back. Compared with the open documents' databases, never followed: one that has closed since is
	not found, and its check went with it. (An address a document opened later has been given: its check runs once, and finds nothing.) */
std::set<IDataBase*> gHeld;

/** Each open document's check: taken off the manager when it waits there, or put back on it. */
void EachCheck(bool putBack)
{
	ISession* const session = GetExecutionContextSession();
	InterfacePtr<IIdleTaskMgr> manager(session, UseDefaultIID());
	if (manager == nil)
		return;
	InterfacePtr<IApplication> application((session != nil) ? session->QueryApplication() : nil);
	InterfacePtr<IDocumentList> documents((application != nil) ? application->QueryDocumentList() : nil);
	const int32 count = (documents != nil) ? documents->GetDocCount() : 0;
	for (int32 i = 0; i < count; ++i)
	{
		IDocument* const doc = documents->GetNthDoc(i);
		IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
		if (db == nil || (putBack && gHeld.find(db) == gHeld.end()))
			continue;
		InterfacePtr<IIdleTask> check(doc, IID_IXREFSTATUSDETECTIDLETASK);
		if (check == nil)
			continue;
		// (REMOVED FIRST WHEN PUTTING BACK TOO: the same task added twice is illegal, and a request may have had InDesign add it since.
		//  RemoveTask and AddTask of the manager, not the task's own UninstallTask and InstallTask: those keep a flag of their own.)
		const uint32 due = manager->RemoveTask(check);
		if (putBack)
			manager->AddTask(check, 0);
		else if (due != static_cast<uint32>(IIdleTask::kEndOfTime))
			gHeld.insert(db);
	}
}

} // anonymous namespace


KESXRefPause::Run::Run()
{
	++gRuns;
}


KESXRefPause::Run::~Run()
{
	if (--gRuns > 0 || gHeld.empty())
		return;
	EachCheck(true);
	gHeld.clear();
}


void KESXRefPause::Hold()
{
	if (gRuns > 0)
		EachCheck(false);
}

// End, KESXRefPause.cpp.
