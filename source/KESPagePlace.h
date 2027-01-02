//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - where an item stands on its page, counted from the page's top left corner.
//
//  geometricBounds counts from the rulers' zero point, which stands where the ruler origin says - the spread, the page, the spine
//  - and page.bounds from the spread's; an arithmetic of the two holds for one setting only. Both boxes are taken to the
//  pasteboard here, as KESSpatial takes them, and one is subtracted from the other: no setting is read and none is changed.
//
//========================================================================================

#pragma once
#ifndef __KESPagePlace_h__
#define __KESPagePlace_h__

#include <string>

class IScript;
class IScriptRequestData;

namespace KESPagePlace
{
	/** pageItem.kesPageBounds([page]) -> [top, left, bottom, right] of its path's box (geometricBounds' box) from the top left corner
		of its page - or of the page given - in the script's units. */
	ErrorCode Read(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** pageItem.kesSetPageBounds(bounds[, page]) -> where it stands then. bounds: [top, left, bottom, right], or [top, left] to move it
		as it is. Written through geometricBounds, whose rules hold: one undo step, a locked item refused. */
	ErrorCode Put(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESPagePlace_h__
