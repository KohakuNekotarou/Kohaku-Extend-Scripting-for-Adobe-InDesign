//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a style's name, the same in every language of InDesign. See KESStyleName.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESStyleName.h"

// Interface includes:
#include "IDataBase.h"
#include "IStyleGroupHierarchy.h"		// GetFullPath

// General includes:
#include "PMString.h"
#include "TextChar.h"					// kTextChar_StyleGroupPathSeparator
#include "WideString.h"

std::string KESStyleName::Of(IDataBase* db, uint32_t id)
{
	if (db == nil || id == 0 || id > 0x7FFFFFFF)
		return std::string();
	const UID uid(id);
	if (!db->IsValidUID(uid))
		return std::string();
	InterfacePtr<IStyleGroupHierarchy> hierarchy(db, uid, UseDefaultIID());
	if (hierarchy == nil)
		return std::string();
	return OfPath(hierarchy->GetFullPath(kFalse));
}

std::string KESStyleName::OfPath(const PMString& untranslatedPath)
{
	const WideString raw(untranslatedPath);
	WideString words;
	for (WideString::const_iterator at = raw.begin(); at != raw.end(); ++at)
	{
		const uint32 c = static_cast<uint32>(*at);
		words.Append(UTF32TextChar((c == static_cast<uint32>(kTextChar_StyleGroupPathSeparator)) ? static_cast<uint32>(kTextChar_Colon) : c));
	}
	PMString plain(words);
	plain.SetTranslatable(kFalse);
	const std::string path = plain.GetUTF8String();
	// (InDesign's own styles: their untranslated names are keys its English string tables turn into these words - measured in
	// another plug-in, 2026-12-11)
	static const char* const kOwnStyles[][2] =
	{
		{ "NormalParagraphStyle",		"[Basic Paragraph]" },
		{ "[No paragraph style]",		"[No Paragraph Style]" },
		{ "[No character style]",		"[None]" },
		{ "[No table style]",			"[No Table Style]" },
		{ "[Normal Graphics Frame]",	"[Basic Graphics Frame]" },
		{ "[Normal Text Frame]",		"[Basic Text Frame]" },
		{ "[Normal Grid]",				"[Basic Grid]" },
	};
	for (size_t k = 0; k < sizeof(kOwnStyles) / sizeof(kOwnStyles[0]); ++k)
		if (path == kOwnStyles[k][0])
			return kOwnStyles[k][1];
	return path;
}

// End, KESStyleName.cpp.
