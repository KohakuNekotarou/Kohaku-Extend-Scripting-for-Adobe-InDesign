//========================================================================================
//
//  KESQuietDoc.h
//
//  A document opened for this plug-in's own reading and closed again: no window, no dialog, no lock file, File > Open
//  Recent as it was, and nobody told (KESDocWatch::Quiet, KESCmdWatch::Quiet) - the caller's record of what its script did
//  never holds it.
//
//  Who opens one: app.kesCheckFile, an IDML or INX to see whether InDesign reads it (KESImportProblems); the export of a
//  document whose cross-references go to documents that are not open (KIDMCPInxSnapshot::Take).
//
//  A document closed here is closed without saving, whatever opening it changed. Main thread.
//
//========================================================================================

#ifndef __KESQuietDoc_h__
#define __KESQuietDoc_h__

#include "IDFile.h"
#include "UIDRef.h"

#include "KESDoor.h"			// KES_API

namespace KESQuietDoc
{
	/** File > Open Recent left as it was while one stands: a file an open put on it is taken off, and room is made first when
		the list is full - a full list drops its oldest without a word. */
	class RecentKept
	{
	public:
		KES_API RecentKept();
		KES_API ~RecentKept();
	private:
		RecentKept(const RecentKept&);
		RecentKept& operator=(const RecentKept&);

		struct Was;
		Was* fWas;
	};

	/** Opens the file with no window and no dialog. The global error is left clear.
		@param doc OUT the document; UIDRef::gNull when it is not opened.
		@return kSuccess, or what InDesign said of it. */
	KES_API ErrorCode Open(const IDFile& file, UIDRef& doc);

	/** Closes it without saving; doc is UIDRef::gNull after. */
	KES_API void Close(UIDRef& doc);

	/** Documents open beside another while it is read, closed as this goes - the last opened first. */
	class Beside
	{
	public:
		KES_API Beside();
		KES_API ~Beside();

		/** Opens one more. @return false when the file is not there or InDesign does not open it. */
		KES_API bool Open(const IDFile& file);

		/** How many this opened. */
		KES_API size_t Count() const;
	private:
		Beside(const Beside&);
		Beside& operator=(const Beside&);

		struct Held;
		Held* fHeld;
	};
}

#endif // __KESQuietDoc_h__

// End, KESQuietDoc.h.
