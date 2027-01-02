//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): the chapters whose page numbers follow a document's.
//
//  A PAGE ADDED TO ONE CHAPTER CHANGES EVERY OPEN ONE AFTER IT, INSIDE THE SAME REQUEST (measured 2026-12-24): with a book open
//   whose page numbers InDesign keeps up by itself, chapter1.pages.add() renumbers the open chapters after it before it returns -
//   an odd number of pages turns their spreads over too, every left page a right one. What takes a copy of a document before it
//   is written to has to reach them in front of that write, not at the first request that names them.
//
//========================================================================================

#ifndef __KESBookOrder_h__
#define __KESBookOrder_h__

#include <string>
#include <vector>

class IDataBase;
class IPMUnknown;

namespace KESBookOrder
{
	/** The open documents that stand after db's document in an open book with automatic page numbers, each once, in the
		document list's order; none for a document of no such book, or one never saved. Main thread. */
	std::vector<IDataBase*> OpenAfter(IDataBase* db);

	/** WHY A SCRIPT CANNOT WORK ON THIS OPEN BOOK, "" when it can: another of the same name was open before it. InDesign finds a book by
		its name alone (measured 2026-12-31, two books called same.indb): the reference it gives for the second is the first's, and even
		by its number the second has no chapters - so what was meant for it was read from, and written to, the other. Main thread.
		@param book IN the book, as any interface of it. */
	std::string HiddenByName(const IPMUnknown* book);
}

#endif // __KESBookOrder_h__
