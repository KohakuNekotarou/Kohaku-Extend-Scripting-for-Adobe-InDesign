//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - PAGE ITEMS PUT SOMEWHERE (2026-11-15): app.kesPutEach(items, places) - letters
//  made into shapes, placed along a line.
//
//  ONE COMMAND FOR THEM ALL: every item's new matrix (KESPlace: its shape kept, turned about its middle, the middle put
//   somewhere) set by one kSetPMMatrixCmdBoss - IPMMatrixListData::Set and SetItemList - so hundreds of letters move in one
//   step a frame, and one door call is one undo step.
//  NOTHING IS PUT BEYOND THE PASTEBOARD: InDesign's command asks nothing (measured 2026-12-13: a rectangle went to 1e300 pt),
//   so a place more than a pasteboard past the spread's is refused (KESItemSize::BeyondPasteboard).
//
//========================================================================================

#pragma once
#ifndef __KESPutItems_h__
#define __KESPutItems_h__

#include "IPMUnknown.h"
#include "OMTypes.h"			// ScriptID

#include <string>

class IScript;
class IScriptRequestData;

namespace KESPutItems
{
	/** app.kesPutEach(items, places): each item's middle put at its row's [x, y] - as the rulers give them, in the script's
		units - and the item turned to its row's angle, as rotationAngle counts it (kesPointsAlong's answer as it is). Its
		shape is kept. One undo step; nothing is answered. Refused in words, nothing moved: no items, a row too few or too many,
		an item locked, in text (itself, or a group or a frame it is in), or of another document, a place beyond the pasteboard. */
	ErrorCode PutEach(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESPutItems_h__
