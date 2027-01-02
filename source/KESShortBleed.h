//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - edges that stop short of the bleed.
//
//  A photograph meant to run off the page and drawn to the trim, or a point into a bleed of nine, looks right on the screen and
//  prints with a hair of paper at its edge. What document.kesItemsLeaving answers does not tell it from one that is right.
//
//  WHAT IS ASKED ABOUT: what paints up to a straight edge that lies along the page's - a rectangle with a fill, a frame whose
//  picture shows (as far as the picture itself goes, where the frame has no fill), a level or an upright line at its ends. Not a
//  turned item, an oval, a frame that paints nothing, a fill of [Paper], a frame that is a line all round, text; nor what does not
//  print - hidden, non-printing, on a layer that is either.
//  WHICH EDGES: the ones that reach the trim, or stop less than two points inside it. Where the next page of the spread lies there
//  is no bleed to reach (KESPageBleed::Round).
//
//========================================================================================

#pragma once
#ifndef __KESShortBleed_h__
#define __KESShortBleed_h__

#include <string>

class IScriptRequestData;
class IScript;

namespace KESShortBleed
{
	/** document.kesShortBleeds([spineToo]) (spread / masterSpread.kesShortBleeds(): that spread's) -> [[item, edge, short, bleed], ...]:
		how far short of the bleed each such edge stops, and how wide the bleed is there, in the script's units. spineToo: the spine side
		of a page that stands alone as well. */
	ErrorCode Find(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESShortBleed_h__

// End, KESShortBleed.h.
