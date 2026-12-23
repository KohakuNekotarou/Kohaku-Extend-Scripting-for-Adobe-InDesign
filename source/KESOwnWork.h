//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): what the scripting side is doing for itself, said for the length of it -
//  so that what is built on top of the scripting side (painters, recorders, guards) can leave it alone (2026-12-21, KES
//  split step 2a).
//
//  THE SCRIPTING SIDE SAYS, WHAT IS BUILT ON IT ASKS. A scope of the scripting side's raises a count while it stands; a
//   painter or a recorder of another part asks the question beside it. The scripting side names no one who asks: with
//   nobody asking, a count goes up and down unheard.
//
//  Each count is a class that raises it in its constructor and lowers it in its destructor - one line at the site, nested
//  scopes counted - and a question that says whether one stands.
//
//========================================================================================

#ifndef __KESOwnWork_h__
#define __KESOwnWork_h__

#include "KESDoor.h"			// KES_API

namespace KESOwnWork
{
	/** "THIS THREAD IS RASTERISING A PAGE FOR THIS PLUG-IN'S OWN READING" - a page's pixel hash, its inks, a picture of
		it, an image file of it (kesExportTIFF, kesExportWebP), capture's and verify's page pictures. They draw with
		kPreviewMode and no view, which is EXACTLY what the Pages panel's thumbnail generator does, so what draws on a page
		cannot tell them apart by their flags; and a mark that is only for the screen, drawn into a picture of a page, would
		be a pixel difference nobody made. So each rasterising site raises this for the duration, and what draws on a page
		for the screen alone draws nothing while it stands. Thread-local: a page may be rasterised on a worker while the
		main thread paints a real thumbnail. */
	class OwnRasterisation
	{
	public:
		KES_API OwnRasterisation();
		KES_API ~OwnRasterisation();
	private:
		OwnRasterisation(const OwnRasterisation&);
		OwnRasterisation& operator=(const OwnRasterisation&);
	};
	KES_API bool16 IsOwnRasterisation();

	/** This thread's own rasterisation is a FILE somebody keeps (kesExportTIFF, kesExportWebP): what draws on a page may put
		into it what it puts on paper - and only that. Raised inside OwnRasterisation; thread-local, nests. */
	class RasterForFile
	{
	public:
		RasterForFile();
		~RasterForFile();
	private:
		RasterForFile(const RasterForFile&);
		RasterForFile& operator=(const RasterForFile&);
	};
	KES_API bool16 IsRasterForFile();

	/** A copy between a store or a clone and a document (keep, the task start's store, a clone's item brought back) - what it
		copies never came from the clipboard, though a frame of a thread is copied with a text's paste commands. Main
		thread; nests. */
	class OwnCopy
	{
	public:
		OwnCopy();
		~OwnCopy();
	private:
		OwnCopy(const OwnCopy&);
		OwnCopy& operator=(const OwnCopy&);
	};
	KES_API bool16 IsOwnCopy();

	/** This plug-in's own housekeeping - a store's copy, a trial, a scroll to show something - and no script's work: what
		records a script's changes records nothing of it. The scripting side's own command watcher has its own scope for
		the same (KESCmdWatch::Quiet), raised beside this one. Any thread may ask; nests. */
	class Housekeeping
	{
	public:
		Housekeeping();
		~Housekeeping();
	private:
		Housekeeping(const Housekeeping&);
		Housekeeping& operator=(const Housekeeping&);
	};
	KES_API bool16 IsHousekeeping();
}

#endif // __KESOwnWork_h__
