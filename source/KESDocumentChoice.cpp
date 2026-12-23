//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESDocumentChoice.cpp - see KESDocumentChoice.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IActiveContext.h"		// GetContextDocument - the active document, as verify picks one
#include "IApplication.h"
#include "IDocument.h"
#include "IDocumentList.h"
#include "ISession.h"

// General includes:
#include "PMString.h"
#include <sstream>

// Project includes:
#include "KESDocumentChoice.h"

/** Finds the document the caller meant, or explains why it cannot.

	THIS COMMENT USED TO SAY "the front one is not available here", AND THAT WAS TOO STRONG.
	What is unavailable in the model half is FRONTMOSTNESS, which is a presentation fact owned by
	the UI - Utils<ILayoutUIUtils>()->GetFrontDocument
	is the UI's answer and returns nil off the main thread. But "which document is ACTIVE" is a
	different question with an answer in architecture: IActiveContext::GetContextDocument. Another plug-in
	reaches for the same one and records why: the two even disagree, whenever
	a story editor window is in front.

	SO THE ORDER IS: what the caller named, then the only one open, then the active one, and a
	refusal that lists the choices only when there is genuinely nothing to go on.
*/
IDocument* KESDocumentChoice::Choose(const std::string& wanted, std::string& why)
{
	InterfacePtr<IApplication> application(GetExecutionContextSession()->QueryApplication());
	if (application == nil)
	{
		why = "the application could not be reached";
		return nil;
	}

	InterfacePtr<IDocumentList> documents(application->QueryDocumentList());
	if (documents == nil)
	{
		why = "the document list could not be reached";
		return nil;
	}

	const int32 count = documents->GetDocCount();
	if (count == 0)
	{
		why = "no document is open, so there is no page to photograph";
		return nil;
	}

	// A number picks by position in the list.
	if (!wanted.empty())
	{
		std::istringstream in(wanted);
		int index = 0;
		if ((in >> index) && in.eof() && index >= 1 && index <= count)
			return documents->GetNthDoc(index - 1);

		// Otherwise it is a name: the whole of one, or else part of one.
		// MORE THAN ONE MATCH IS REFUSED, WITH THE LIST (2026-10-12). The first document in the list
		//  used to be taken in silence, so document="report" photographed report-old.indd as readily
		//  as report.indd - and twodoc, which asks the same question here, could compare the wrong
		//  pair. A whole-name match still wins over partial ones.
		IDocument* exact = nil;
		IDocument* partial = nil;
		int32 exactCount = 0, partialCount = 0;
		std::ostringstream exactList, partialList;
		for (int32 i = 0; i < count; ++i)
		{
			IDocument* candidate = documents->GetNthDoc(i);
			if (candidate == nil)
				continue;

			PMString name;
			candidate->GetName(name);
			name.SetTranslatable(kFalse);
			const std::string utf8 = name.GetUTF8String();
			if (utf8 == wanted)
			{
				if (exactCount++ == 0)
					exact = candidate;
				exactList << "\n  " << (i + 1) << ". " << utf8;
			}
			else if (utf8.find(wanted) != std::string::npos)
			{
				if (partialCount++ == 0)
					partial = candidate;
				partialList << "\n  " << (i + 1) << ". " << utf8;
			}
		}

		if (exactCount == 1)
			return exact;
		if (exactCount == 0 && partialCount == 1)
			return partial;

		if (exactCount == 0 && partialCount == 0)
		{
			why = "no open document matches \"" + wanted + "\"";
			return nil;
		}

		why = "\"" + wanted + "\" matches more than one open document, so this will not pick one - "
			  "pass document= with the number from this list:"
			  + (exactCount > 1 ? exactList.str() : partialList.str());
		return nil;
	}

	if (count == 1)
		return documents->GetNthDoc(0);

	// WITH SEVERAL OPEN AND NONE NAMED, THE ANSWER IS THE ACTIVE DOCUMENT - and this used to be
	// a refusal. Two things forced the change, on 2026-08-26:
	//
	//   1. verify had to answer the same question and answered it differently. Two tools in one
	//      server disagreeing about "which document?" is the shape behind
	//      seven real bugs here. One door, one answer.
	//   2. The refusal was a dead end at the worst moment. "Show me what just happened" arriving as
	//      "tell me which of your documents you meant" costs a round trip to answer something
	//      InDesign already knows.
	//
	// THE LIST IS STILL PRINTED WHEN THERE IS NO ACTIVE DOCUMENT, because then there genuinely is
	// nothing to guess with, and naming the choices beats naming the problem.
	{
		ISession* const session = GetExecutionContextSession();
		IActiveContext* const active = (session != nil) ? session->GetActiveContext() : nil;
		IDocument* const contextDoc = (active != nil) ? active->GetContextDocument() : nil;
		if (contextDoc != nil)
			return contextDoc;
	}

	// NAMED, NOT NUMBERED, in the refusal: a caller who has to pick needs to see what the
	// choices are, and an index without a name tells them nothing about which is which.
	std::ostringstream o;
	o << count << " documents are open and none of them is active, so this needs to be told which "
		 "one - pass document= with a number or part of a name:";
	for (int32 i = 0; i < count; ++i)
	{
		IDocument* candidate = documents->GetNthDoc(i);
		if (candidate == nil)
			continue;
		PMString name;
		candidate->GetName(name);
		name.SetTranslatable(kFalse);
		o << "\n  " << (i + 1) << ". " << name.GetUTF8String();
	}
	why = o.str();
	return nil;
}

// End, KESDocumentChoice.cpp.
