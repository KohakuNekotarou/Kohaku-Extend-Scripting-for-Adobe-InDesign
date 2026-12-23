//========================================================================================
//
//  KESShortcutsDom.h - the Keyboard Shortcuts dialog's work as the DOM (2026-11-03, after KESShortcut - menuAction.shortcuts
//  .add and app.removeContextShortcut in KohakuExtendScript - and the dialog read with KIDMCP: the DOM has applyShortcutSet and
//  nothing else; here adding and removing too, and the four the dialog alone has - New Set, Delete Set, saving, Show Set):
//    menuAction.kesShortcuts                          - Current Shortcuts: [[context, keys], ...]
//    menuAction.kesAddShortcut(keys[, context])       - Assign (refused while another action holds the keys there)
//    menuAction.kesRemoveShortcut(keys[, context])    - Remove
//    app.kesActionIDForShortcut(keys[, context])      - Currently Assigned to (no context: as the keys would run now)
//    app.kesShortcutContexts                          - the Context list: [[name, as the dialog shows it], ...]
//    app.kesAllShortcuts                              - Show Set: [[actionID, area, name, context, keys], ...]
//    app.kesShortcutSets                              - the Set list: [[name, editable, inUse], ...]
//    app.kesNewShortcutSet(name[, basedOn])           - New Set (made the set in use by the DOM's applyShortcutSet)
//    app.kesDeleteShortcutSet(name)                   - Delete Set
//  The work is the UI half's (IKESUiReader - the shortcut manager and the shortcut sets are the user interface's plug-ins'); this
//  file reads the request and writes the answer. Main thread, a script's request.
//
//========================================================================================

#pragma once
#ifndef __KESShortcutsDom_h__
#define __KESShortcutsDom_h__

#include "ScriptData.h"

#include <string>

class IScript;
class IScriptRequestData;

namespace KESShortcutsDom
{
	/** One of the read-only properties above, appended for this object. kFailure with `why` when it cannot be read. */
	ErrorCode Get(const ScriptID& propID, IScriptRequestData* data, IScript* script, std::string& why);

	/** One of the methods above, its answer appended. kInvalidParameterError or kFailure with `why` when it cannot be done. */
	ErrorCode Call(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESShortcutsDom_h__

// End, KESShortcutsDom.h.
