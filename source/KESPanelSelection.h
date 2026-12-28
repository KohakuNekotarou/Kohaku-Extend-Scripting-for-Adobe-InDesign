//========================================================================================
//
//  KESPanelSelection.h - document.kesSelectedSwatches / kesSelectedLayers / kesSelectedHyperlinks / kesSelectedBookmarks /
//  kesSelectedConditions / kesSelectedArticles (2026-12-14): the rows selected in six of InDesign's panels, read and
//  written.
//
//  A script cannot know what a person has selected in a panel - the DOM's Panel has a name and visible, nothing more.
//  These go the way
//  kesSelectedLinks and kesSelectedPages went (KESLayoutWindowsDom), for six panels more, through one reading of the
//  panels' trees in the UI half (KESUIPanelSelection): a row's NodeID says which object it stands for - the public
//  UIDNodeID's UID, or its own words (NodeIDClass::GetDescription, "Swatch UID:<n>").
//  What the UI half answers, and what a script gives, is checked here to be an object of the panel's kind in this document
//  before it is used: the one place that question is asked.
//
//========================================================================================

#ifndef __KESPanelSelection__
#define __KESPanelSelection__

#include <string>

class IDataBase;
class IScript;
class IScriptRequestData;

namespace KESPanelSelection
{
	/** The panels, as IKESUiReader::PanelSelection / SelectInPanel take them. The numbers cross from one half to the other:
		a panel is only ever appended. */
	enum Panel { kSwatches = 0, kLayers = 1, kHyperlinks = 2, kBookmarks = 3, kConditions = 4, kArticles = 5, kPanelCount = 6 };

	/** document.kesSelected<...> for the panel its property names, read or written. A refusal is said in `why`. */
	ErrorCode Access(IScriptRequestData* data, IScript* script, int32 panel, std::string& why);
}

#endif // __KESPanelSelection__

// End, KESPanelSelection.h.
