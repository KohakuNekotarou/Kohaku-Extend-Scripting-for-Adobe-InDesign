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
#include "FileUtils.h"
#include "IDFile.h"
#include "PMString.h"
#include "PersistUtils.h"			// GetDataBase

#include <algorithm>

// Project includes:
#include "KESBookOrder.h"


static std::string FileOf(IBook* book)
{
	PMString path = FileUtils::SysFileToPMString(book->GetBookFileSpec());
	path.SetTranslatable(kFalse);
	return path.GetUTF8String();
}


std::string KESBookOrder::HiddenByName(const IPMUnknown* object)
{
	ISession* const session = GetExecutionContextSession();
	InterfacePtr<IBook> book(object, UseDefaultIID());
	InterfacePtr<IBookManager> books(session, UseDefaultIID());
	if (book == nil || books == nil)
		return std::string();
	IDataBase* const own = ::GetDataBase(book);
	PMString name(book->GetBookTitleName());
	name.SetTranslatable(kFalse);
	for (int32 b = 0; b < books->GetBookCount(); ++b)
	{
		IBook* const one = books->GetNthBook(b);		// not counted - no Query in the name
		if (one == nil || !one->IsOpen())
			continue;
		if (::GetDataBase(one) == own)
			return std::string();		// (the first of its name)
		PMString other(one->GetBookTitleName());
		other.SetTranslatable(kFalse);
		if (other.Compare(kFalse, name) == 0)
			return "two open books are called \"" + std::string(name.GetUTF8String()) + "\", and InDesign finds a book by its name alone: it would take "
				   + FileOf(one) + " for " + FileOf(book) + ". The second can be worked on once the first is closed (app.books[" + std::to_string(b)
				   + "].close() - a person's book: ask them), or under another name";
	}
	return std::string();
}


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
