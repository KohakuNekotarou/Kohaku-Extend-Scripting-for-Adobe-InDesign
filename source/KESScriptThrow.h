//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): how a script provider refuses - in words ("kes: <why>"), or the way
//  InDesign refuses a write to a read-only property. The two script providers share it: the scripting side's
//  (KESScriptProvider.cpp) and Kohaku MCP for Adobe InDesign's own (KIDMCPMcpScriptProvider.cpp), so a refusal reads the same
//  whichever of them answers.
//
//  INLINE FUNCTIONS AND NOTHING ELSE. No static, no cache, no registration: code with no state, which each provider -
//   and, once the two parts are two plug-ins, each .pln - may compile a copy of (KES split design 7.4).
//
//========================================================================================

#ifndef __KESScriptThrow_h__
#define __KESScriptThrow_h__

#include "ErrorUtils.h"
#include "IScriptErrorUtils.h"
#include "IScriptRequestData.h"
#include "PMString.h"
#include "Utils.h"

#include <string>

namespace KESScriptThrow
{
	/** A refusal in words: thrown to the script as "kes: <why>" under `code`, which is handed back to return.
		(Built with SetUTF8String, never the constructor from a literal: a literal is taken for a string KEY, looked up in the
		tables, and a key may come back as something else.) */
	inline ErrorCode Throw(ErrorCode code, const std::string& why)
	{
		PMString text;
		text.SetUTF8String(std::string("kes: ") + why);
		text.SetTranslatable(kFalse);
		ErrorUtils::PMSetGlobalErrorCode(code, &text);
		return code;
	}

	/** A module's answer handed on: a failure it gave words for is thrown in them; one without words goes as its code alone. */
	inline ErrorCode Thrown(ErrorCode result, const std::string& why)
	{
		return (result != kSuccess && !why.empty()) ? Throw(result, why) : result;
	}

	/** A write to a read-only property, refused. The .fr says kReadOnly, so the engine refuses an assignment before it
		reaches this provider; this is the backstop, and it refuses the way the base class refuses writes to the read-only
		properties IT owns (CScriptProvider.cpp) rather than with a bare kFailure, which says nothing and raises an assert
		(guide vol1-11).
		GUARDED: THE ARROW, NOT THE RESULT. Utils<T>::operator-> hands its interface back unchecked; Exists() is the SDK's
		 test. Without the facade there is no way to set the message at all, and the bare kFailure then still beats crashing
		 on the arrow. */
	inline ErrorCode RefuseWrite(IScriptRequestData* data, ScriptID propID)
	{
		Utils<IScriptErrorUtils> scriptErrorUtils;
		return scriptErrorUtils.Exists() ? scriptErrorUtils->SetReadOnlyPropertyErrorData(data, propID) : kFailure;
	}
}	// namespace KESScriptThrow

#endif	// __KESScriptThrow_h__
