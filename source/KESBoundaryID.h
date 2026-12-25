//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (KES): what both halves have to agree on - the product's name, version and PluginIDs.
//
//  One definition, two plug-ins: the resources, the .rc files and the code of both halves read these. The UI half names the model
//  half's PluginID in its PluginDependency; the model half never names the UI half's but to say of a list which plug-ins are its
//  own (KESPlugInManager.cpp).
//
//========================================================================================

#ifndef __KESBoundaryID_h__
#define __KESBoundaryID_h__

#include "SDKDef.h"
#include "KESDoorID.h"		// kKESPrefix

#define kKESCompanyValue	"Kohaku Company"	// Company name displayed externally (the Missing Plug-in dialog, the .rc files).
#define kKESProductName		"Kohaku Extend Scripting for Adobe InDesign"	// What a person reads: Help > Manage Plug-ins, File Properties > Details.
#define kKESVersion			"0.4.2"		// The product's version, one number in both halves and in Kohaku MCP for Adobe InDesign, whose zip holds both (0.4.0 = the first of this name).
#define kKESCopyright		"Copyright (c) 2026 Kohaku Company. All rights reserved."	// Both .rc files: this plug-in's own line, not the SDK's.

// The halves' internal names, which are the names of their files too: KohakuExtendScripting.pln and KohakuExtendScriptingUI.pln, each with
// its "(... Resources)" folder. They must match the projects' TargetName.
#define kKESPluginName		"KohakuExtendScripting"
#define kKESUIPluginName	"KohakuExtendScriptingUI"

// PluginIDs:
DECLARE_PMID(kPlugInIDSpace, kKESPluginID, kKESPrefix + 0)
DECLARE_PMID(kPlugInIDSpace, kKESUIPluginID, kKESPrefix + 128)

// Displayed in the Missing Plug-in dialog, for a document that holds data of this plug-in.
#define kKESMissingPluginURLValue	"https://github.com/KohakuNekotarou/Kohaku-Extend-Scripting-for-Adobe-InDesign"
#define kKESMissingPluginAlertValue	"This document holds data of Kohaku Extend Scripting for Adobe InDesign, a free plug-in. You can get it at the address below."

#endif // __KESBoundaryID_h__
