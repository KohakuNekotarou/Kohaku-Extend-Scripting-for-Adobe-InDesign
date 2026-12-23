//========================================================================================
//
//  KESUIActionNames.h - an action's or a panel's name as a person reads it on the menu. Both the kes names
//  (app.kesPlugInDetails) and the listing of actions stand on these. NO STATE HERE, so either plug-in may compile this file for itself.
//
//========================================================================================

#ifndef __KESUIActionNames_h__
#define __KESUIActionNames_h__

#include "PMString.h"

#include <string>

namespace KESUIActionNames
{
	/** The menu's accelerator marks taken out; a doubled one is a real ampersand. */
	std::string WithoutMnemonics(const std::string& raw);

	/** The name translated, without its accelerator mark. */
	std::string DisplayName(PMString name);

	/** DisplayName, marked when the string table gave a key back instead of words. */
	std::string ShownName(PMString raw);

	/** A name without the "(L)" a Japanese UI shows after it. */
	std::string WithoutTrailingAccelerator(std::string s);
}

#endif // __KESUIActionNames_h__

// End, KESUIActionNames.h.
