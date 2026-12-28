//========================================================================================
//
//  KESDoorID.h - the few IDs of the scripting extension (KES) that Kohaku MCP for Adobe InDesign names too.
//
//  KES's prefix, the interfaces handed over (IKESLogReader.h, IKESUiReader.h, IKESXsltExport.h), its Python language's boss, and
//  the script codes both sides use. A door header (KESDoor.h): kept small, so that a new kes element does not change the door.
//  Everything else of KES's stands in KESID.h, KESUIID.h and KESScriptingDefs.h, which KES's own files alone include.
//
//========================================================================================

#ifndef __KESDoorID_h__
#define __KESDoorID_h__

#include "SDKDef.h"

#define kKESPrefixNumber	0x1ECA00		// Adobe gave the band 0x1ECA00-0x1ECAFF to this product: + 0 to + 127 the model half's, + 128 to + 255 the UI half's, in every ID space but the ScriptInfoIDs' (KESID.h).
#define kKESPrefix			RezLong(kKESPrefixNumber)

// Python as one of InDesign's scripting languages (KESPythonLang.cpp): the language's script manager, its one
// engine and its runner - a .py in the Scripts panel is run by it.
DECLARE_PMID(kClassIDSpace, kKESPythonMgrBoss, kKESPrefix + 16)
// InDesign's own user interface for the kes names - the front layout view, panels by name, the Book, Pages and Links panels,
// the shortcuts - implemented in the UI half and queried from here (IKESUiReader.h): these readings call UI components, which a
// model plug-in may not.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESUIREADER, kKESPrefix + 9)	// (+ 0 was its number before two functions were added at its end)
// The command log (KESLog.h): what the UI half's log dialog reads it through (IKESLogReader.h). On
// kSessionBoss, where the log window finds it.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESLOGREADER, kKESPrefix + 2)
// XSLT 2.0 and 3.0 on InDesign's own XML export: what the export's dialog tells, through a panel of Kohaku MCP for Adobe
// InDesign's (IKESXsltExport.h). On kUtilsBoss.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESXSLTEXPORT, kKESPrefix + 8)

// Script codes (four characters, KESScriptingDefs.h has the scheme) that a script name of each side uses.
enum KESDoorScriptCodes
{
	en_KESPython				= 'nKMy',	// n=enumerator  K=Kohaku  M=MCP  y=pYthon: the language, as IScriptManager::GetLanguageEnumerator names it
	p_KESPixelBounds				= 'pKIb'	// b=bounds - the area, [y1, x1, y2, x2] as geometricBounds (an argument)
};

#endif // __KESDoorID_h__
