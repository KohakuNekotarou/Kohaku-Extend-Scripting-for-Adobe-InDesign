//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESPythonHost - Python's part of the host (KESHost.h): asked in front of every run of Python's, and told what its
//  scripts do that the host may have to know.
//
//  The language (KESPythonLang) runs whoever's script it is given. What is built on the scripting side may have to stand
//  around some of them - a script a caller outside InDesign sent is held back while it runs - and which, and with what, is the
//  host's own to say: what Begin gives back stands until the run's end.
//
//  A RUN THE HOST DID NOT LET THROUGH DOES NOT RUN. Begin's refusal is the run's own failure, in words - and an exception
//   inside it is a refusal too: a run that was to be held back does not run free because something broke on the way. The same
//   of a function handed to InDesign: one the host could not note is not handed over.
//
//  WITH NO HOST every run begins with nothing around it, and what a function said goes where a person reads it (the command
//   log).
//
//  THE MAIN THREAD ONLY.
//
//========================================================================================

#ifndef __KESPythonHost_h__
#define __KESPythonHost_h__

#include <memory>
#include <string>

/** Implemented by the host. */
class IKESPythonHost
{
public:
	/** What stands around a run: from its beginning until this is destroyed, at its end. */
	class Around
	{
	public:
		virtual ~Around() {}
	};

	/** A run that is about to begin. */
	struct Run
	{
		enum Kind
		{
			kFile,			// a .py
			kText,			// a script given as text
			kFunction		// a function of a script's that InDesign calls back
		};
		Kind		kind = kText;
		std::string	name;				// kFile: the .py's full path, UTF-8
		long long	function = 0;		// kFunction: the number it was handed over by (HandsOver)
		bool		inside = false;		// it begins inside another run of Python's
	};

	/** A run is about to begin: Python runs, and the script has what InDesign hands it.
		@return what stands around it - or nil: it is not to run, and `why` says why. */
	virtual std::unique_ptr<Around> Begin(const Run& run, std::string& why) = 0;

	/** A function of a script's is handed to InDesign, which calls it whenever it likes from now on (Begin, kFunction). */
	virtual void HandsOver(long long function) = 0;

	/** A request a script made of the DOM is over, and what it scheduled is processed. Not told inside a function InDesign is
		calling back: InDesign is then in the middle of what it called it from. */
	virtual void RequestDone() = 0;

	/** What a function InDesign called back said where nobody was reading: the traceback of one that raised, what one printed
		while no script ran.
		@param head IN what happened, a line. @param what IN the words. */
	virtual void Hears(const std::string& head, const std::string& what) = 0;

protected:
	virtual ~IKESPythonHost() {}
};

namespace KESPythonHost
{
	typedef std::unique_ptr<IKESPythonHost::Around> Around;

	/** @param around OUT what stands around the run until it is let go - nil with no host.
		@return false: the run is not to run, and `why` says why. */
	bool Begin(const IKESPythonHost::Run& run, Around& around, std::string& why);

	/** @return false: the function is not to be handed over. */
	bool HandsOver(long long function);

	void RequestDone();

	/** @return false with no host: nobody heard it. */
	bool Hears(const std::string& head, const std::string& what);
}

#endif // __KESPythonHost_h__

// End, KESPythonHost.h.
