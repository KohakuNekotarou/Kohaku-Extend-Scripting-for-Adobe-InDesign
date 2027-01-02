//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - one request of the scripting DOM, made for a script in a language this plug-in runs
//  (Python, 2026-11-13). It knows nothing of the language: what comes in and goes out are KESWire values, and the
//  engine whose DOM is asked is the caller's - so the next language asks through the same door with its own engine.
//
//  AN OBJECT IS ITS SPECIFIER. No IScript is kept from one request to the next: an object comes in as the specifier
//   IScriptUtils::GenerateSpecifier wrote for it, is resolved for the request and let go at its end (an object held while
//   its document closes ends InDesign). One whose object is gone is refused in words.
//
//  THE REQUESTS - arguments[0] is a text that names one; names are the DOM's own, as this engine's language spells them:
//     app                                         the application: an object
//     class, name                                 what a class has - a record, each member's name to
//                                                    a property     [ "p", "rw" or "ro" ]
//                                                    a method       [ "m", parameter name ... ]
//                                                    a collection   [ "c", its element class, { method of the collection: [ parameter name ... ] } ]
//                                                 and last, under the name "(bases)" when it has any: [ "b", the classes
//                                                 it is based on, nearest first ]
//     enums                                       the enumerations' names
//     enum, name                                  one enumeration - a record, each value's name to the enumerator
//     help, name, words                           what the DOM says of a class or an enumeration, as text (the dom tool's
//                                                 report); with words, of its members that hold them
//     get, object, property                       the property's value
//     set, object, property, value                nothing
//     count, object, collection                   how many it holds
//     item, object, collection, form, key         "index" (a number; below zero counts from the end), "name", "id": the object.
//                                                 "all" (no key), "range" (a list of two: numbers, names or objects): a list of
//                                                 them - but a range of TEXT is the one object from the first's beginning to
//                                                 the last's end, as a script's range of text is
//     call, object, method, { parameter: value }  what the method answers
//     get / set / call, [ object ... ], ...        the same made of several objects in ONE request - one step of undo for a
//                                                 set or a call: a get and a call answer the list of what each object answered
//     look, document or nothing, target, page, what, [ box ] or nothing, pad, dpi
//                                                 a picture of it for the answer (Looks): what is said of it, a text
//     step, "begin", name                         ONE STEP OF UNDO from here to "end", by that name: true when it was begun -
//                                                 false inside a run that is one step already, or inside another step
//     step, "end", ran                            the step ended. ran true: it stands. false: what it did is taken back,
//                                                 all of it - unless a document came, went or was saved inside it; the
//                                                 answer is then the words that say it stands (nothing otherwise)
//     callc, object, collection, method, { ... }  the same for a method of the collection's (add)
//                                                 (the parameter withProperties, a record of the made object's properties
//                                                  by name: they ride in the request, each under its own ID, and the
//                                                  object is made with them)
//
//  VALUES. A measurement comes as the number a script reads - in the engine's units, as the DOM itself converts it - and
//   goes in as a number in those units or as a text with its unit ("10mm"): the DOM's own rule (ScriptData.h, HOW UNITS
//   WORK). An enumerator carries its code and, when the DOM names it, "Enumeration.VALUE". A date travels as MICROSECONDS
//   since 1970 (the DOM's own is Windows' file time; whole seconds until 2026-11-16).
//
//  WHAT IT KEEPS. No request is made while an earlier error is still raised, nor of a DOM set to an older version than
//   this InDesign's. An error a request leaves raised is that request's refusal, and is cleared. The main thread only.
//   What it leaves to its caller - the language's runner, which is the script engine's part in InDesign's own design:
//   the script counted as active on the engine while it runs (IScriptEngine::IncrementActiveScriptCount), and the
//   commands InDesign scheduled processed after a set and after a method (Handle's scheduled).
//
//========================================================================================
#ifndef __KESDomRequest_h__
#define __KESDomRequest_h__

#include <vector>

#include "KESWire.h"
#include "KESDoor.h"			// KES_API

class IScriptCoreFunctor;
class IScriptEngine;
class ScriptData;

namespace KESDomRequest
{
	// One request, in the DOM of this engine. False: answer is a kError - InDesign's code and words when it refused.
	// scheduled: the request was a set or a method, which may leave commands InDesign only scheduled (a document's close).
	// THE CALLER PROCESSES THEM - IScriptRunner::ProcessScheduledCmds of the language's runner ("Process any commands
	//  that were scheduled during a script request") - AFTER THIS RETURNS, when the request, its data and every object it
	//  resolved are let go: an object of a document held while the document closes ends InDesign.
	bool Handle(IScriptEngine* engine, const std::vector<KESWire>& arguments, KESWire& answer, bool& scheduled);

	// Whether a request of a Python script's is being handled now, asked in this engine - the one its requests are asked in
	// (ExtendScript's default engine's context, so that they read ExtendScript's names): what InDesign does during it in
	// that engine is the Python script's (2026-11-22, D8: kesWatchedCommands named a Python caller "main"). A script of
	// another engine run inside it (a .jsx with its own #targetengine) is not, nor one of this engine's own that the Python
	// script runs in it (app.doScript of a text) - the engine runs a script then that it did not when the request began
	// (IScriptEngine::IsScriptActive). One running in it at both - a .jsx that runs a .py that runs a .jsx - reads as the
	// Python script's. The main thread only.
	bool AskedOf(const IScriptEngine* engine);

	// A value InDesign hands a script outside a request - an argument of its run (IScriptRunner's DefineGlobal) - as it
	// travels: what a request's answer of that value would be, an object as its specifier in this engine's DOM.
	// False and why: a value a script cannot hold, or a DOM that cannot be asked (as Handle refuses).
	bool Value(IScriptEngine* engine, const ScriptData& value, KESWire& out, std::string& why);

	// The other way, outside a request too: the value a script's run ended with, for whoever ran the script from another
	// language (app.kesDoPython) - as the DOM takes a value a script hands it: an object found by the specifier it
	// travelled by, a dict as a record of properties. False and why: a value the DOM has no kind for, an object that is
	// not there any more, a dict whose key is no property's name - or, dropUnknownNames (2026-11-22, D11: a function's value
	// kesTrial hands back), that key's field left out, as ExtendScript leaves out a field of no property's name (measured:
	// {name: "x", k: 1, label: "L"} came back ({name:"x", label:"L"})).
	bool Data(IScriptEngine* engine, const KESWire& value, ScriptData& out, std::string& why, bool dropUnknownNames = false);

	// What was learnt of the DOM's classes, let go (InDesign is ending).
	void Forget();

	// A FUNCTION OF A SCRIPT'S AS A VALUE (an event's listener): it crosses as a number (KESWire::kFunction), and what
	// InDesign holds is a functor - IScriptCoreFunctor, an object on a boss of the language's own, as each of InDesign's
	// languages has one (kJavaScriptFunctorBoss ...). The language makes it from the number and reads the number back from
	// one of its own; set once, by the language's runner. Without them a function is refused as a value, in words.
	// make: a new reference, or nil. read: false for a functor that is not this language's.
	typedef IScriptCoreFunctor* (*MakeFunction)(long long number);
	typedef bool (*ReadFunction)(IScriptCoreFunctor* function, long long& number);
	void Functions(MakeFunction make, ReadFunction read);

	// A PICTURE FOR WHOEVER READS THE ANSWER OF A SCRIPT'S RUN (indesign.look): drawn at the line that asks, so a thing is seen before a change and
	// after it, and inside a trial. Who runs scripts for a reader of pictures (KMCP) sets what draws them, for as long as one runs; with none the
	// request says that there is nobody to show it to. NOTHING OF IT IS AN ERROR: a picture that cannot be drawn is words (said) - an error
	// would end the script, and with it take back the work it was to show.
	struct LookAsked
	{
		LookAsked() : document(0), part(false), pad(false), dpi(0.0) { box[0] = box[1] = box[2] = box[3] = 0.0; }
		int			document;		// its place among the open ones (IDocumentList), from 1; 0: a file
		std::string	target;			// "page:3", "page:1-6", "spread:2", "parent:A-Parent", "item:229", "pdf:<path>" - capture's own words
		std::string	page;			// of a file: "2", "1-4"; "" for its first
		std::string	what;			// what it is, in the words of who asked: "p.3", "TextFrame 229 on p.2"
		bool		part;			// box is a part of the page "page:N"
		double		box[4];			// top, left, bottom, right as shares of the page's own height and width, from its top-left
		bool		pad;			// with a little round it
		double		dpi;			// 0: as it fits
	};
	typedef void (*Look)(const LookAsked& asked, std::string& said);
	KES_API Look Looks(Look look);		// answers the one that stood before, to be put back

	// How many steps of undo scripts opened themselves (the request "step") have been taken back so far - their block was
	// left by an error. Counted up, never down: a caller reads it before a run and after, and the difference is that
	// run's - what its answer has to say of the changes it lists (they are not there). The main thread only.
	size_t StepsTakenBack();

	// The enumerators and fonts that were set, with no error raised, and read as another right after, in words, one a line - "" when
	// there are none (a Japanese line-breaking set where InDesign's language version has none: the property stays as it was, and says
	// nothing). Told once; a script's run begins with none. The main thread only.
	KES_API std::string TakeNotTaken();

	// The text objects a script was given that do not go along with their characters - more were held at once than are kept
	// (KESKeptText) - when something was changed after them; 0 otherwise. Told once; a script's run begins with none.
	KES_API int TakeTextNotKept();

	// The first few properties a script set, each once - "ViewPreference.horizontalMeasurementUnits = MeasurementUnits.MILLIMETERS,
	// ..." - "" for none. Told once; a script's run begins with none. The main thread only.
	KES_API std::string TakeSets();
	// What a script's requests did outside any document, a sentence each - a library written, a package made or refused. Told once; a script's run begins with none.
	KES_API std::vector<std::string> TakeRemarks();
	KES_API bool TakeObjectsSet();				// whether any was set of an object in a document, and no setting of the document's. Told once.
	KES_API std::string TakeDocumentSets();		// of those, the settings of a document itself: its grids, its footnotes, its page size

	// The documents that had none of InDesign's own line-breaking (kinsoku) or spacing (mojikumi) sets, which were brought in
	// because a script set a property to one of them, a line each with what is taken now - "" for none. An English InDesign makes
	// documents without them. Told once; a script's run begins with none. The main thread only.
	KES_API std::string TakeBroughtIn();

	// WHAT INDESIGN HANDS A FUNCTION IT CALLS BACK - an event's listener is handed the event - lives for the call, and an
	// object of that kind need not be found again by a reference (an event is in no collection). So the runner makes one of
	// these around the call and makes the call's values ready through it: every object in them is held to the scope's end,
	// and a request that names one by the reference it travelled by reaches the object itself. One InDesign gives no
	// reference for travels by its place among those held. The main thread only.
	// Nothing of a document is to outlive its close: the scope ends before the runner returns, and the commands a
	//  function scheduled (a close) are processed after that - by whoever called the function, not inside it.
	class Held
	{
	public:
		Held();
		~Held();
		// As KESDomRequest::Value, the value's objects held.
		bool Value(IScriptEngine* engine, const ScriptData& value, KESWire& out, std::string& why);
	private:
		size_t fMark;
		Held(const Held&);
		Held& operator=(const Held&);
	};

	// One of the lines of ExtendScript a language's own module runs through app.doScript - 'alert', 'confirm', 'prompt', 'open',
	// 'save', 'save_at', 'folder' (the choosers), 'locale' - or "" for a name there is none of. The module asks for the text here
	// and hands it to app.doScript: the request knows it then, as a script that writes to no document (no task start taken).
	std::string OwnExtendScript(const std::string& name);

	// What a script is asking of the DOM at this moment - "set TextFrame.rotationAngle = 1e+300 of /document[...]" - or "": for
	// the crash record (KIDMCPCrashWatch), which reads it while the process dies. A fixed buffer; the main thread writes it.
	KES_API const char* AskedNow();

	// WHAT A SCRIPT DID LAST, for the same record: the requests it asked, and the lines it printed - what a script prints is
	// handed over when it ends, and goes with the process when it does not. back 0 is the latest; "" when there is none that
	// far back, or no run is going. Cleared as a run begins that is inside no other. Fixed buffers; the main thread writes them.
	KES_API const char* AskedLately(size_t back);
	KES_API const char* PrintedLately(size_t back);

	// What a script wrote to sys.stdout or sys.stderr: kept by its lines (PrintedLately). The main thread only.
	void NotePrinted(const std::string& text);

	// How many requests scripts have asked of the DOM since InDesign started. The same before and after a script: it asked none.
	KES_API unsigned long long AskedCount();

	// A script runs from here to the scope's end: the language's runner makes one around each run, after the run is
	// marked running and before the script starts - so it ends before that mark does.
	// oneStep: the run itself is one step of undo already (the runner's entire-script mode - a job's call, a trial): the
	// request "step" then opens none of its own (see the request). A run inside a run that is one step is inside it.
	// At its end a step the script opened and never closed - its block left by no road Python knows - is taken back:
	// left open, it would take every command after it, a person's included, into a step nobody closes.
	// Nested, the state of the run outside comes back, and its step is left to it. The main thread only.
	class Run
	{
	public:
		explicit Run(bool oneStep);
		~Run();
	private:
		bool fWasOneStep;
		bool fStepWasOpen;
		Run(const Run&);
		Run& operator=(const Run&);
	};

	// TYPE SIZES IN A UNIT OF THEIR OWN (2026-12-18 - run_python / read_python type_units=, KESTypeUnits): while one stands,
	//  the numbers of the type-size properties (pointSize, leading, baselineShift, opticalMarginSize, leadingKeyIncrement,
	//  baselineShiftKeyIncrement - each read in points and divided, each written as "<points>pt" - and rubyFontSize and
	//  kentenFontSize, numbers of points to InDesign whatever the units) cross a Python script's requests in that unit,
	//  whatever units= or the script's own measurementUnit put lengths in. 0 points per unit: nothing converted.
	//  The main thread only; nested, the one outside comes back.
	class TypeUnits
	{
	public:
		KES_API explicit TypeUnits(double pointsPerUnit);
		KES_API ~TypeUnits();
		// The values converted, either way, while this one stood.
		KES_API size_t Converted() const;
	private:
		double fBefore;
		size_t fMark;
		TypeUnits(const TypeUnits&);
		TypeUnits& operator=(const TypeUnits&);
	};
}

#endif // __KESDomRequest_h__
