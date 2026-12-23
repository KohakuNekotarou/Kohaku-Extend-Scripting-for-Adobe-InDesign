# Kohaku Extend Scripting for Adobe® InDesign®

Adobe and InDesign are either registered trademarks or trademarks of Adobe in the United States and/or other
countries. This plug-in is not made, sponsored or endorsed by Adobe.

The source of an Adobe InDesign C++ SDK Plug-In that extends what a script can do in InDesign:

- **What InDesign's object model does not offer** - properties, methods and events whose names begin with `kes`: `app.kesRecentFiles`, `document.kesQuery`, `pageItem.kesOffsetPath` and many more, for ExtendScript, UXP, COM and Python.
- **Python, as one of InDesign's own scripting languages.** Beside ExtendScript (`.jsx`) and UXP (`.idjs`), InDesign runs Python (`.py`): a `.py` in the Scripts panel runs with a double-click, as a `.jsx` does, with InDesign's whole object model by the names ExtendScript uses, and `app.doScript(source, ScriptLanguage.KES_PYTHON)` runs Python from ExtendScript, UXP and COM. Python 3.14 comes with the plug-in: nothing to install.

Every name, with samples to copy: https://kohakunekotarou.github.io/KohakuMCPforInDesign/
Python in InDesign, with samples to copy: https://kohakunekotarou.github.io/KohakuMCPforInDesign/python.html

## Download
The plug-in built from this source comes in the download of **Kohaku MCP for Adobe InDesign**, which is built on it, for Windows and Adobe InDesign 2026 (21.x):
https://github.com/KohakuNekotarou/KohakuMCPforInDesign/releases

**You can use it without the MCP server, and without any AI.** The zip holds two plug-ins, each in a folder of its own:

```text
KohakuMCPforInDesign-0.4.0.zip
  Win64_KohakuMCPforInDesign
    KohakuExtendScripting      this plug-in: the script functions and Python - works alone
    KohakuMCPforInDesign       the MCP server for Claude Code - needs the folder above
```

- **The script functions and Python only:** put the one folder `KohakuExtendScripting` into InDesign's `Plug-Ins` folder, with InDesign quit. Its one menu item is its name and version, under `Help` > `About Plug-Ins` > `Kohaku Plug-Ins`; it has no window, and opens no door.
- **With the MCP server too:** put `Win64_KohakuMCPforInDesign` in whole.

This is a test version, before it goes to Adobe Exchange.

## Note
It is free, and comes as is, without warranty: see `LICENSE`.
Run only scripts you trust: a Python script, like a `.jsx`, can do whatever a program on your PC can.

## The source
The source of version 0.4.0 is in this repository, under the MIT License (`LICENSE`). libwebp's sources in `third_party` keep their own license (`THIRD-PARTY-NOTICES.txt`). Up to 0.3.16 it was part of Kohaku MCP for Adobe InDesign, and published in that repository.

With the source open, people without deep knowledge of programming can keep extending InDesign's scripting, for as long as InDesign lasts, by asking an AI to do it. You can also take only the extensions you want, change how they behave to your liking, and build them into a plug-in of your own.

### What is not in it
- The task start: `app.kesTaskStart()`, `app.kesTaskEnd()`, `app.kesTaskChanges()`, `story.kesTaskStartContents`, and each document's own (`document.kesTaskStart()`, `kesTaskEnd()`, `kesTaskChanges()`, `kesTaskStartStamp`). They work with a comparison of two versions of a document that is shared with another product, and that part is not published. The download has them; a plug-in built from this source does not.
- Kohaku XSLT, whose XPath it uses: a repository of its own, https://github.com/KohakuNekotarou/KohakuXSLT. The Rust part takes it from the folder `KohakuXSLT` beside this one's.
- CPython: `third_party/cpython/fetch.ps1` fetches it from python.org.
- The MCP server: it is Kohaku MCP for Adobe InDesign's, and published as the download only.
- The comments were written while it was being made: some name parts that are not published, or tell how something was measured.

### If you build on this code: two things InDesign reads by name
What you add to InDesign's scripting is also how InDesign writes and reads IDML files, snippets (`.idms`), InCopy files and libraries. Two things to know before you add to it:

- **An enumerator named as one of InDesign's own must take InDesign's code.** These files hold enumerator values by name (`"Wavy"`, `"None"`, `"Default"`), and InDesign turns a name into a code by looking it up among all the enumerators loaded - InDesign's and every plug-in's. If a plug-in gives one of InDesign's names a code of its own, which code the name means depends on which plug-ins are loaded, and InDesign can read its own files wrong. That is what this code did up to 0.3.6: ten enumerators had InDesign's names and their own codes. While the plug-in was loaded, values written "Unknown" in an IDML were refused; with other plug-ins loaded too, a condition in an IDML or a snippet was not made, and values written "Default" were refused. Among your own enumerators, too, keep one code for one name. Before you build, check every enumerator name in your `.fr` against InDesign's scripting type library (`Resources for Visual Basic.tlb`, in InDesign's Scripting Support folder): this repository's enumerators named as InDesign's are in `source/KESScriptingDefs.h`, with InDesign's codes.
- **A property you add to an object in a document is written into IDML.** InDesign writes every scripting property of a page item, a story, a font, a document... into an exported IDML file, whether or not anyone used it, and reads it back on opening - into a file that may go to someone without your plug-in. To keep one out and still have it in scripting, add a second `VersionedScriptElementInfo` resource whose context is `kINXScriptManagerBoss` and list it under a `Provider` of `kNotSupported`. InDesign's SDK describes this in `source/sdksamples/basicshape/BscShp.fr` ("the preferred approach going forward"); this repository does it in `source/KES.fr` (search for `kNotSupported`).
- To see what InDesign skipped reading a file - an unknown property, a value it does not take - this plug-in has `app.kesCheckFile(file)`: it reads the file and keeps nothing. `app.kesValidateFile(file)` checks the file as it is written against InDesign's own schema, without opening it.

### If you ship a plug-in built on this code: two requests
The MIT License asks only that the copyright notice and the licence text stay with the code. Beyond that, two requests - requests, not conditions:

- **Say where it came from.** In your plug-in's About box or its README: "Based on Kohaku Extend Scripting for Adobe InDesign by KohakuNekotarou".
- **Give it a name and IDs of its own.** Please do not ship it under the name Kohaku, and do not keep this plug-in's IDs: its plug-in prefix (registered with Adobe for this plug-in), the script IDs listed in `SCRIPT-IDS.md`, and the `kes` at the head of its script names. Two plug-ins with the same IDs or the same script names in one InDesign collide - yours and this one, in the same person's InDesign. Adobe registers a prefix of your own for you (the InDesign SDK's documentation says how).

## IDs registered with Adobe
So that no two plug-ins take the same, Adobe registers the numeric prefix of a plug-in's IDs and the four-character codes (ScriptIDs) of what it adds to InDesign's scripting. The list, with each one's state: `SCRIPT-IDS.md`.

## Questions, bugs and ideas
On Kohaku MCP for Adobe InDesign's [Discussions](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/discussions). A security problem: please report it privately, as that repository's [SECURITY.md](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/blob/main/SECURITY.md) says.

## Sponsors
https://github.com/sponsors/KohakuNekotarou

## About Creation
This plug-in was designed and implemented by **KohakuNekotarou** in collaboration with Anthropic's AI, **Claude (Claude Code)**.
