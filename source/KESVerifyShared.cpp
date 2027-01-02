//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the part of KESVerify both plug-ins use: a page's name as a person reads it.
//  The scripting DOM's index names the page of a note with it (KESIndexNotes). See KESVerifyShared.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IBoolData.h"
#include "IDocument.h"
#include "IHierarchy.h"			// GetSpreadUID - a master page is told by its spread
#include "IMasterSpread.h"
#include "IPageList.h"			// page labels a person can act on - sections mean these are not 1..n
#include "ISpreadList.h"
#include "PersistUtils.h"		// ::GetDataBase
#include "PMString.h"
#include "SpreadID.h"			// IID_IHIDESPREADBOOLDATA

#include "KESLayoutName.h"
#include "KESVerifyShared.h"


namespace
{

/** A PMString as UTF-8, untranslated. */
std::string Utf8(PMString s)
{
	s.SetTranslatable(kFalse);
	return s.GetUTF8String();
}

}	// anonymous namespace


/** A page as a person reads it - "p.iv" (its label: sections exist) or "master A-Master" - and its ordinal, 1-based in
	the document, or 0 for a master page. The master is told by its spread (IMasterSpread), not by GetPageIndex, whose
	header does not say what it answers for a page the document's page list does not hold. */
std::string KESVerify::PageWords(IDocument* doc, IDataBase* db, UID page, int32& ordinal)
{
	ordinal = 0;
	{
		InterfacePtr<IHierarchy> pageHier(db, page, UseDefaultIID());
		InterfacePtr<IMasterSpread> master(db, (pageHier != nil) ? pageHier->GetSpreadUID() : kInvalidUID, UseDefaultIID());
		if (master != nil)
		{
			PMString name;
			master->GetName(&name);
			return "master " + Utf8(name);
		}
	}
	InterfacePtr<IPageList> pages(doc, UseDefaultIID());
	const int32 index = (pages != nil) ? pages->GetPageIndex(page) : -1;
	if (index < 0)
		return std::string();
	ordinal = index + 1;
	PMString label;
	pages->GetPageString(page, &label, kFalse, kFalse);
	return "p." + Utf8(label) + KESLayoutName(db, page);
}


std::string KESVerify::PageName(IDataBase* db, uint32 page)
{
	if (db == nil || page == 0)
		return std::string();
	InterfacePtr<IDocument> doc(db, db->GetRootUID(), UseDefaultIID());
	int32 ordinal = 0;
	return (doc != nil) ? KESVerify::PageWords(doc, db, UID(page), ordinal) : std::string();
}


std::string KESVerify::PrintedName(IDocument* doc, UID page)
{
	InterfacePtr<IPageList> pages(doc, UseDefaultIID());
	PMString printed;
	if (pages != nil && pages->GetPageIndex(page) >= 0)
		pages->GetPageString(page, &printed, kTrue, kFalse, kDefaultPageType, kTrue, kFalse);		// (without the hidden spreads' pages)
	return Utf8(printed);
}


void KESVerify::PrintedApart(IDocument* doc, std::vector<PrintedPage>& out)
{
	InterfacePtr<IPageList> pages(doc, UseDefaultIID());
	InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
	if (pages == nil || spreads == nil)
		return;
	const auto read = [doc, &pages, &out](int32 index) {
		const UID page = pages->GetNthPageUID(index);
		PMString name;
		pages->GetPageString(page, &name, kTrue, kFalse);
		const PrintedPage one = { index, Utf8(name), PrintedName(doc, page), false };
		if (one.fName != one.fPrinted)
			out.push_back(one);
	};
	// (Every page is asked only where one can differ: after a hidden spread, or in a chapter whose first page does.)
	bool hidden = false;
	for (int32 s = 0; s < spreads->GetSpreadCount() && !hidden; ++s)
	{
		InterfacePtr<IBoolData> hides(::GetDataBase(doc), spreads->GetNthSpreadUID(s), IID_IHIDESPREADBOOLDATA);
		hidden = hides != nil && hides->Get();
	}
	const int32 count = pages->GetPageCount();
	if (count > 0)
		read(0);
	for (int32 p = 1; p < count && (hidden || !out.empty()); ++p)
		read(p);
	for (PrintedPage& one : out)
	{
		InterfacePtr<IHierarchy> page(::GetDataBase(doc), pages->GetNthPageUID(one.fIndex), UseDefaultIID());
		InterfacePtr<IBoolData> hides(::GetDataBase(doc), page != nil ? page->GetSpreadUID() : kInvalidUID, IID_IHIDESPREADBOOLDATA);
		one.fHidden = hides != nil && hides->Get();
	}
}


namespace
{

/** The runs of pages that follow one another in apart, hidden or not: [from, to] by their places in it. A few, and how many more. */
std::vector<std::pair<size_t, size_t> > RunsOf(const std::vector<KESVerify::PrintedPage>& apart, bool hidden)
{
	std::vector<std::pair<size_t, size_t> > runs;
	for (size_t i = 0; i < apart.size(); ++i)
	{
		if (apart[i].fHidden != hidden)
			continue;
		if (!runs.empty() && runs.back().second + 1 == i && apart[i].fIndex == apart[i - 1].fIndex + 1)
			runs.back().second = i;
		else
			runs.push_back(std::make_pair(i, i));
	}
	return runs;
}

const size_t kRunsNamed = 6;

std::string AndMore(size_t runs)
{
	return runs > kRunsNamed ? " and " + std::to_string(runs - kRunsNamed) + " more" : std::string();
}

}	// anonymous namespace


std::string KESVerify::HiddenWords(const std::vector<PrintedPage>& apart)
{
	const std::vector<std::pair<size_t, size_t> > runs = RunsOf(apart, true);
	std::string words;
	for (size_t r = 0; r < runs.size() && r < kRunsNamed; ++r)
		words += (r > 0 ? ", p." : "p.") + apart[runs[r].first].fName + (runs[r].second > runs[r].first ? "-" + apart[runs[r].second].fName : std::string());
	return words + AndMore(runs.size());
}


std::string KESVerify::RenumberedWords(const std::vector<PrintedPage>& apart, std::string* own)
{
	const std::vector<std::pair<size_t, size_t> > runs = RunsOf(apart, false);
	std::string words;
	for (size_t r = 0; r < runs.size() && r < kRunsNamed; ++r)
	{
		const PrintedPage& from = apart[runs[r].first];
		const PrintedPage& to = apart[runs[r].second];
		const bool several = runs[r].second > runs[r].first;
		const std::string name = from.fName + (several ? "-" + to.fName : std::string());
		words += (r > 0 ? ", p." : "p.") + name + (several ? " print as " : " prints as ") + from.fPrinted + (several ? "-" + to.fPrinted : std::string());
		if (own != nullptr)
			*own += (r > 0 ? ", " : "") + name;
	}
	return words + AndMore(runs.size());
}
