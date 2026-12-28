//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a style's name, the same in every language of InDesign.
//
//  MAIN THREAD. It reads only.
//
//========================================================================================

#ifndef __KESStyleName_h__
#define __KESStyleName_h__

#include <cstdint>
#include <string>

class IDataBase;
class PMString;

namespace KESStyleName
{
	/** A style's name in Find/Change's tree: its untranslated full path, its group and its name joined by ":" (GetFullPath
		joins them with a private-use character drawn as nothing), InDesign's own styles as the English InDesign's panels name
		them ([Basic Paragraph], [No Paragraph Style], [None], [Basic Graphics Frame] ...) - the same in every language of
		InDesign. Empty: no style of the document's. */
	std::string Of(IDataBase* db, uint32_t id);

	/** The same name from the style's untranslated path (IStyleGroupHierarchy::GetFullPath(kFalse)): its groups joined by ":". */
	std::string OfPath(const PMString& untranslatedPath);
}

#endif // __KESStyleName_h__

// End, KESStyleName.h.
