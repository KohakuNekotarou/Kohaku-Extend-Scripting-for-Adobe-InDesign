//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting (KESUI)
//
//  KESUIPanelSelection.h - the rows selected in six of InDesign's panels (Swatches, Layers, Hyperlinks, Bookmarks,
//  Conditional Text, Articles), read and written for document.kesSelected<...> (2026-12-14; the model half's
//  KESPanelSelection asks through IKESUiReader::PanelSelection / SelectInPanel).
//
//  A row's NodeID says which object it stands for: the public UIDNodeID's UID, or the number in its own description
//  (NodeIDClass::GetDescription - "Swatch UID:<n>", "Item UID:<n> Is Layer:1", "Item UID:<n> ,Article UID: <n> ,..." -
//  measured 2026-11-10). The description is a debugging aid and may change with a
//  version: rows that say nothing are reported in words, not read as none. Whether a UID is of the panel's kind is the
//  model half's question, asked there alone.
//
//========================================================================================

#ifndef __KESUIPanelSelection__
#define __KESUIPanelSelection__

#include <string>
#include <vector>

class IDataBase;

namespace KESUIPanelSelection
{
	/** The UIDs of the rows selected in the panel (a KESPanelSelection::Panel), in the panel's order.
		@return false with `why` empty when the panel is not shown or shows another document than db's (the panels show the
				front document's) - an empty answer; false with `why` when the rows do not say what they stand for. */
	bool Read(IDataBase* db, int32 panel, std::vector<UID>& outRows, std::string& why);

	/** These rows selected in the panel and no other - [] none: the panel shown first, a closed parent opened, the first row
		scrolled into view. db must be the front document's. Every UID must have a row, or nothing is selected.
		@return false with `why` when it is not done. */
	bool Select(IDataBase* db, int32 panel, const std::vector<UID>& rows, std::string& why);
}

#endif // __KESUIPanelSelection__

// End, KESUIPanelSelection.h.
