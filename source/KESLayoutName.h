//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - WHICH ALTERNATE LAYOUT A PAGE IS IN, for whoever names it. Each layout counts its pages
//  from 1: "p.1" alone names three pages of a document with three layouts.
//
//========================================================================================

#pragma once
#ifndef __KESLayoutName__
#define __KESLayoutName__

#include "IDataBase.h"
#include "IPageList.h"
#include "ISection.h"
#include "ISectionList.h"
#include "PMString.h"

#include <string>

/** The layout a page is in, as " (Letter V)", to stand after the page's name - "" in a document whose sections are all of one layout. */
inline std::string KESLayoutName(IDataBase* db, const UID& page)
{
	if (db == nil || page == kInvalidUID)
		return std::string();
	InterfacePtr<ISectionList> sections(db, db->GetRootUID(), UseDefaultIID());
	const int32 count = (sections != nil) ? sections->GetSectionCount() : 0;
	if (count < 2)
		return std::string();
	InterfacePtr<IPageList> pages(sections, UseDefaultIID());
	const int32 own = (pages != nil && pages->GetPageIndex(page) >= 0) ? pages->GetSectionIndex(page) : -1;
	if (own < 0 || own >= count)
		return std::string();
	const auto layoutOf = [&sections](int32 at)
	{
		InterfacePtr<ISection> section(sections->QueryNthSection(at));
		PMString name;
		if (section != nil)
			section->GetNamedLayout(&name);
		name.SetTranslatable(kFalse);
		return std::string(name.GetUTF8String().c_str());
	};
	const std::string mine = layoutOf(own);
	if (mine.empty())
		return std::string();
	for (int32 i = 0; i < count; ++i)
	{
		// (A section begun by hand carries no layout's name: it parts the pages of the layout it stands in.)
		const std::string other = (i != own) ? layoutOf(i) : mine;
		if (!other.empty() && other != mine)
			return " (" + mine + ")";
	}
	return std::string();
}

#endif // __KESLayoutName__
