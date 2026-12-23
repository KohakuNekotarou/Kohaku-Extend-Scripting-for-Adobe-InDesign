//========================================================================================
//
//  KESDocSignal.h
//
//  What a document signal is about: its document's name and its database. Header-only and stateless, so the scripting
//  side's responder (KESDocWatch) and the record built on it (KIDMCPDocRecord) both read a signal the same way (the KES
//  split's rule for code with no state: it may be compiled into both sides).
//
//  INVALID FOR FOUR SIGNALS. The SDK's docwatch sample names them: BeforeNewDoc, BeforeOpenDoc, AfterSaveACopy and
//  AfterCloseDoc - by then the document is gone. That is why a close's name and database are taken one signal earlier,
//  at kBeforeCloseDoc.
//
//========================================================================================

#ifndef __KESDocSignal_h__
#define __KESDocSignal_h__

#include "IDocument.h"
#include "IDocumentSignalData.h"
#include "isignalmgr.h"			// lower case, as the SDK ships it
#include "PMString.h"
#include "UIDRef.h"

#include <string>

namespace KESDocSignal
{
	/** The document a document-signal is about, as UTF-8, or an empty string when it cannot be had. */
	inline std::string DocNameFrom(ISignalMgr* signalMgr)
	{
		InterfacePtr<IDocumentSignalData> data(signalMgr, UseDefaultIID());
		if (data == nil)
			return std::string();

		const UIDRef ref = data->GetDocument();
		if (ref.GetDataBase() == nil || ref.GetUID() == kInvalidUID)
			return std::string();

		InterfacePtr<IDocument> doc(ref, UseDefaultIID());
		if (doc == nil)
			return std::string();

		PMString name;
		doc->GetName(name);
		name.SetTranslatable(kFalse);		// the name is data, not a key of the string table
		return std::string(name.GetUTF8String());
	}

	/** The database a document-signal is about, or nil. The same four signals as DocNameFrom carry none. */
	inline IDataBase* DataBaseFrom(ISignalMgr* signalMgr)
	{
		InterfacePtr<IDocumentSignalData> data(signalMgr, UseDefaultIID());
		if (data == nil)
			return nil;

		return data->GetDocument().GetDataBase();
	}
}

#endif // __KESDocSignal_h__
