//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESBookOrder.cpp - see KESBookOrder.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"
#include "IBook.h"
#include "IBookContentMgr.h"		// FindContentByName - a document's place in the book
#include "IBookManager.h"
#include "IBookPaginateOptions.h"	// GetAutoRepaginateFlag
#include "IDataBase.h"
#include "IDocument.h"
#include "IDocumentList.h"
#include "ISession.h"

// General includes:
#include "IDFile.h"
#include "PersistUtils.h"			// GetDataBase

#include <algorithm>

// Project includes:
#include "KESBookOrder.h"


std::vector<IDataBase*> KESBookOrder::OpenAfter(IDataBase* db)
{
	std::vector<IDataBase*> after;
	const IDFile* const file = (db != nil) ? db->GetSysFile() : nil;
	ISession* const session = GetExecutionContextSession();
	if (file == nil || session == nil)
		return after;
	InterfacePtr<IBookManager> books(session, UseDefaultIID());
	InterfacePtr<IApplication> app(session->QueryApplication());
	InterfacePtr<IDocumentList> docs(app != nil ? app->QueryDocumentList() : nil);
	if (books == nil || docs == nil)
		return after;
	for (int32 b = 0; b < books->GetBookCount(); ++b)
	{
		IBook* const book = books->GetNthBook(b);		// not counted - no Query in the name
		if (book == nil || !book->IsOpen())
			continue;
		InterfacePtr<IBookPaginateOptions> numbering(book, UseDefaultIID());
		InterfacePtr<IBookContentMgr> chapters(book, UseDefaultIID());
		int32 place = -1;
		if (numbering == nil || !numbering->GetAutoRepaginateFlag() || chapters == nil
			|| chapters->FindContentByName(*file, place) == kInvalidUID)
			continue;
		for (int32 d = 0; d < docs->GetDocCount(); ++d)
		{
			IDocument* const doc = docs->GetNthDoc(d);
			IDataBase* const other = (doc != nil) ? ::GetDataBase(doc) : nil;
			const IDFile* const its = (other != nil && other != db) ? other->GetSysFile() : nil;
			int32 at = -1;
			if (its != nil && chapters->FindContentByName(*its, at) != kInvalidUID && at > place
				&& std::find(after.begin(), after.end(), other) == after.end())
				after.push_back(other);
		}
	}
	return after;
}
