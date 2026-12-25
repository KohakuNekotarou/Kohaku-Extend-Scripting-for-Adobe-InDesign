//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the part of KESValuesTool both plug-ins use: the stories an edit left
//  damaged, composed before a read, so the read runs no command of its own (KESIndex, KESXPath); and the task
//  start's every value - what app.kesTaskChanges() compares, and task_diff of Kohaku MCP for Adobe InDesign. See
//  KIDMCPValuesTool.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IActiveContext.h"			// TaskChangesDocument - the active document
#include "IApplication.h"			// TaskChangesDocument - the documents that hold a task start's values
#include "IDataBase.h"
#include "IDocument.h"
#include "IDocumentList.h"
#include "IFrameList.h"				// a story an edit left damaged
#include "IFrameListComposer.h"
#include "IScript.h"				// a text variable's instance, asked what it shows
#include "ISession.h"
#include "IStoryList.h"
#include "ITextModel.h"
#include "IUIDIterator.h"
#include "IWaxStrand.h"
#include "TextID.h"					// kFrameListBoss, kCalculatedTextVariableBoss

#include "KESValuesToolShared.h"
#include "KESWriteGate.h"		// OtherWayToTake - the caller's own way to take a start, in a refusal

#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>


namespace
{


}	// anonymous namespace


/* Each story of the document an edit left damaged, composed (the way KESRunInStyles' ComposeIfDamaged does one). */
void KESValuesTool::ComposeWhatEditsLeftDamaged(IDocument* doc)
{
	if (doc == nil)
		return;
	IDataBase* const db = ::GetDataBase(doc);
	InterfacePtr<IStoryList> stories(doc, UseDefaultIID());
	if (db == nil || stories == nil)
		return;
	IDataBase::SaveRestoreModifiedState keepClean(db);
	for (int32 i = 0; i < stories->GetAllTextModelCount(); ++i)
	{
		InterfacePtr<ITextModel> model(stories->GetNthTextModelUID(i), UseDefaultIID());
		if (model == nil)
			continue;
		InterfacePtr<IWaxStrand> strand(static_cast<IWaxStrand*>(model->QueryStrand(kFrameListBoss, IID_IWAXSTRAND)));
		InterfacePtr<IFrameList> frames(strand, UseDefaultIID());
		// Asked whatever the frame list says of its damage: inside an abortable step it says none after a frame was resized
		// (KESMissingGlyphs.cpp, StoryToRead).
		if (frames == nil)
			continue;
		InterfacePtr<IFrameListComposer> composer(frames, UseDefaultIID());
		if (composer != nil)
			composer->RecomposeThruLastFrame();
	}
}

