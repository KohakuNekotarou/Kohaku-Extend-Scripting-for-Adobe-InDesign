//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting (KES) - a picture engraved (2026-12-14): pageItem.kesEngrave([settings[, guides]]) makes, just in
//  front of a picture, one compound path of lines that follow its shapes and swell where it is dark - a wood engraving's
//  lines, as InDesign's own paths. The arithmetic is the Rust part's (rust/kid-formula's engrave, through
//  rust/include/kid/kid_engrave.h); here the picture is drawn (KESPictureRaster), the guides are read, and the item is
//  made in one undo step.
//
//  THE ENGRAVING IS WORKED OUT IN THE PLANE THE PICTURE IS DRAWN IN - its spread's coordinates, the raster's - and the
//   outlines are carried back to the pasteboard after: a spread can stand turned on the pasteboard (Rotate Spread View).
//
//========================================================================================

#pragma once
#ifndef __KESEngrave_h__
#define __KESEngrave_h__

#include "IPMUnknown.h"			// ErrorCode
#include "OMTypes.h"			// ScriptID

#include <string>

class IScript;
class IScriptRequestData;

namespace KESEngrave
{
	/** pageItem.kesEngrave([settings[, guides]]): the item made - one compound path on the picture's layer, just in front of
		the picture (or of the group it stands in), filled with [Black] and with no stroke. One undo step, Engrave Picture.
		Not kSuccess, with why and nothing made: settings that cannot be read, guides that are not paths of this document, a
		picture that hangs in text or stands on a locked layer, nothing dark enough, too many points. */
	ErrorCode Engrave(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESEngrave_h__

// End, KESEngrave.h.
