//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - page items bent along a line, and unbent.
//
//    pageItem.kesBendAlong(line[, stretch[, level[, offset[, flip[, twist]]]]])   pageItem.kesBendAgain([force])
//    pageItem.kesUnbend([force])   pageItem.kesBent   document.kesBendAllAgain()
//
//  A path item, or a group's: the box round them all is laid on the line from its left edge on, and what stands up in it
//  stands off the line. The arithmetic is the Rust part's (rust/kid-formula's curve, through rust/include/kid/kid_bend.h);
//  this file finds the paths, the line and what they remember, and writes them.
//
//  Nothing is lost by bending: each path item keeps its shape as it was, and how it was bent, in its label kesBend - so
//   every bend is of that shape and not of the last one, and kesUnbend gives it back. Labels are InDesign's own: they go
//   along into a copy, an IDML and a snippet, and a computer without this plug-in opens the document as it is.
//  A path changed by hand since is not written over: the label holds what the path as the bend left it is known again by.
//   Made larger or smaller evenly it is still that path, and is bent that much larger. kesBendAgain and kesUnbend refuse such an item unless they are told to; kesBendAlong takes what it finds as the
//   shape to bend.
//  The line carries a mark (its label kesBendLine), because its number changes when it is copied or comes in from an IDML:
//   an item's own line is the one of its number and mark, a copied item's the nearest of those with the mark.
//
//========================================================================================

#pragma once
#ifndef __KESBend_h__
#define __KESBend_h__

#include "ScriptingID.h"		// ScriptID

#include <string>

class IScript;
class IScriptRequestData;

namespace KESBend
{
	/** pageItem.kesBendAlong: one undo step, Bend Along Path. The answer is how many points the paths have afterwards. Each
		of these gives why in words when it refuses, and nothing is changed then. */
	ErrorCode Along(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** pageItem.kesBendAgain: bent anew along its line as the line is now, as large as the item is now. The same answer. */
	ErrorCode Again(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** pageItem.kesUnbend: the shape as it was, and forgotten. The same answer. */
	ErrorCode Unbend(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** document.kesBendAllAgain: kesBendAgain for every bent item of the document's spreads and parent spreads, a bent line
		before what is bent along it; one undo step. The answer: [[item, why], ...], those that could not be. */
	ErrorCode AllAgain(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);

	/** pageItem.kesBent: whether the item - or, of a group, anything in it - remembers a shape it was bent from. */
	ErrorCode GetBent(const ScriptID& propID, IScriptRequestData* data, IScript* script);
}

#endif // __KESBend_h__

// End, KESBend.h.
