//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - THE TEXT A SCRIPT HOLDS GOES ALONG WITH ITS CHARACTERS (2026-12-30)
//
//  InDesign's own reference of a text object is a range of numbers - (story/character[4] to story/character[7]) - and a
//  language that finds its objects again by their references (Python) went on with the old numbers after an edit in front of
//  them: "for p in story.paragraphs: p.insertionPoints[0].contents = '* '" wrote its marks into the middle of the words, and
//  a word written to after its removal overwrote the text beside it. ExtendScript holds the object itself (getElements()).
//
//  Measured (a probe): the text object InDesign answered, held,
//  follows its characters through edits in front of it, inside it and after it, through a step taken back, and says it was
//  deleted when its story goes - and a request made of it needs no finding (0.45 ms each).
//
//  So a text object answered to a language is kept here under a number, which travels with its reference (KESWire::i of a
//  kObject). The language lets it go when it holds it no longer. kMostKept at once: each costs every edit of its story about
//  6 microseconds (20,000 of them: 0.12 s an edit) - one past them is found by its numbers, as all were.
//
//  WHAT A TEXT COVERS AFTER ITS OWN CONTENTS WERE SET IS WHAT WAS PUT THERE. InDesign's own object keeps the length it had: a
//  word of three letters set to five covered three of them, and the next contents set left the other two behind.
//
//  MAIN THREAD ONLY.
//
//========================================================================================

#pragma once
#ifndef __KESKeptText_h__
#define __KESKeptText_h__

#include <string>

#include "RequestContext.h"
#include "ScriptingDefs.h"		// ScriptID

class IDataBase;
class IScript;
class ITextModel;
struct KESWire;

namespace KESKeptText
{
	/** The object kept, when it is one of a text's (className: its class by the name a script writes) - its number, or 0. */
	long long Keep(IScript* object, const std::string& className);

	enum State
	{
		kUnknown,		// no such number: let go of, or its document closed - its reference finds it, or does not
		kStands,
		kGone			// its text was deleted
	};

	/** The object of the number, a reference of the caller's (AddRef'd) - nil but for kStands. */
	State Find(const ScriptInfo::RequestContext& context, long long number, IScript*& out);

	/** Whether the text stands at other numbers than when it was kept: the reference the language holds is no more its own. */
	bool Moved(const ScriptInfo::RequestContext& context, long long number);

	/** Whether two numbers cover the same characters of one story now. */
	bool Same(const ScriptInfo::RequestContext& context, long long one, long long other);

	/** Let go: one; every one an answer holds that nobody will be given; every one of a document that is closing (nil: all). */
	void LetGo(long long number);
	void LetGo(const KESWire& answer);
	void Forget(IDataBase* closing);

	/** A request that may have changed a document was made. */
	void NoteWrite();

	/** How many text objects were answered and not kept, kMostKept being held, since this was last asked - 0 when nothing was
		changed after them. */
	int TakeUnkept();

	/** Around a request that writes the object's own text (Writes): Done, once it was made, has the object cover what stands
		there now. Nothing for a number of 0. */
	class Written
	{
	public:
		Written(const ScriptInfo::RequestContext& context, long long number);
		~Written();
		void Done();

		/** contents = ... (alone or in properties), changeText(), changecase()...: what leaves other characters where the object's were. */
		static bool Writes(const std::string& operation, const std::string& member, const KESWire& given);

	private:
		ScriptInfo::RequestContext	fContext;
		long long		fNumber;
		ITextModel*		fModel;
		int32			fFrom;
		int32			fLength;
		int32			fThread;		// how long its story thread was
		Written(const Written&);
		Written& operator=(const Written&);
	};
}

#endif // __KESKeptText_h__

// End, KESKeptText.h.
