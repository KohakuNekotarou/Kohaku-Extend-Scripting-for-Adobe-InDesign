//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign: a swatch's name as the DOM says it. A tint answers its colour's own name - "Black" for
//  "[Black] 60%" - and what it is a tint of alone says nothing of how much.
//
//========================================================================================

#ifndef __KESSwatchName_h__
#define __KESSwatchName_h__

#include "IColorOverrides.h"
#include "IRenderingObject.h"

#include "PMString.h"

#include <string>

/** The swatch's name, a tint's with its percentage: "Tomato 12%", "[Black] 60%". "" for a colour with no name. */
inline PMString KESSwatchName(const IRenderingObject* swatch)
{
	PMString name(swatch->GetSwatchName());
	name.SetTranslatable(kFalse);
	InterfacePtr<const IColorOverrides> overrides(swatch, UseDefaultIID());
	if (overrides == nil || overrides->GetTint() < 0 || name.IsEmpty())
		return name;
	const std::string base = name.GetUTF8String();
	const bool own = base == "Black" || base == "Paper" || base == "Registration";		// (InDesign's own stand in brackets in a tint's name)
	PMString said((own ? "[" : ""), PMString::kUnknownEncoding);
	said.Append(name);
	said.Append(PMString(((own ? "] " : " ") + std::to_string(static_cast<int>(::ToDouble(overrides->GetTint()))) + "%").c_str(), PMString::kUnknownEncoding));
	said.SetTranslatable(kFalse);
	return said;
}

#endif // __KESSwatchName_h__
