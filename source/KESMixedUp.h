//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESMixedUp.h - InDesign has started with its plug-ins mixed up: said before it falls, with what puts it right.
//
//  WHAT HAPPENS (InDesign 21.6.1, measured 2026-12-22; the SDK's own samples, unchanged, do the same). InDesign registers its plug-ins
//  anew when one was added, was taken away or has another date. Otherwise it starts from the list it saved, and joins that list to
//  the files it finds BY POSITION - and it finds them in the order of their folders' names. So after a plug-in's folder was moved or
//  renamed, with nothing else changed, every plug-in between the old place and the new one is taken for its neighbour: its .pln is
//  loaded under the other's PluginID, what it registered is not found, and InDesign falls while it starts, or comes up without it.
//  Every start is like that until something makes InDesign register its plug-ins again.
//
//  WHAT IS DONE ABOUT IT. The list is whole when InDesign loads the first .pln of all, and a mixed-up one shows: an entry is named after
//  its file, and there it has the file of another entry. The first .pln of ours to be loaded looks. If anything is mixed up, ours or
//  not, it tells the person, and names the file to delete: InDesign SavedData, the saved list - without it InDesign registers every plug-in
//  anew. It changes nothing itself. Nothing can be said when InDesign falls before it loads one of ours.
//
//  Compiled into each .pln that asks: both halves of Kohaku Extend Scripting and of Kohaku MCP for Adobe InDesign.
//
//========================================================================================

#ifndef __KESMixedUp_h__
#define __KESMixedUp_h__

#include "PlugIn.h"

namespace KESMixedUp
{
	/** What a .pln's GetPlugIn() returns in place of the SDK's plain PlugIn (sdksamples/common/SDKPlugInEntrypoint.cpp says to write
		one's own for a call at the start). product: the name a person knows the .pln by. */
	class Entry : public PlugIn
	{
	public:
		explicit Entry(const wchar_t* product) : fProduct(product) {}

		/** Looks, once in a run whichever .pln is the first. Does not return when a person chooses to close an InDesign that is still
			starting. */
		virtual bool16 Load(ISession* session);

	private:
		const wchar_t* const fProduct;
	};

	/** An entry of InDesign's list has the file of another. Some milliseconds; main thread. */
	bool Now();
}

#endif // __KESMixedUp_h__

// End, KESMixedUp.h.
