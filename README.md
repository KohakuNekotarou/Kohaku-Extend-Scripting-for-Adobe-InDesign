# Kohaku Extend Scripting for Adobe® InDesign®

**What InDesign's scripting cannot do, added to it. And Python, beside ExtendScript and UXP.**

Open source, under the MIT License. A C++ plug-in for Windows and Adobe InDesign 2026 (21.x), built with Adobe's InDesign SDK.

It is made in spare time and given to everyone. If it helps you, please help it go on: [**Sponsors**](https://github.com/sponsors/KohakuNekotarou)

## [Download](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/releases)

One zip, for Windows and InDesign 2026: [which folder to put in](#use-it).

## Samples and help

- [**Script functions**](https://kohakunekotarou.github.io/KohakuMCPforInDesign/) - every function the plug-in adds, with samples to copy. The new ones are marked.
- [**Python in InDesign**](https://kohakunekotarou.github.io/KohakuMCPforInDesign/python.html) - how to run it, with samples to copy.
- [**Discussions**](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/discussions) - questions, wishes and reports.

<sub>Adobe and InDesign are either registered trademarks or trademarks of Adobe in the United States and/or other countries. This plug-in is not made, sponsored or endorsed by Adobe.</sub>

## What it adds

**More than 300 properties, methods and events** that InDesign's object model does not offer. Their names begin with `kes`, and they work in ExtendScript, UXP, COM and Python.

```javascript
var doc = app.activeDocument;

doc.kesShortBleeds();                       // what stops short of the bleed, at which edge, and by how much
doc.stories[0].kesMissingGlyphs;            // the characters that would print as pink boxes
doc.kesQuery("select style, count(*) from paragraphs group by style");   // which styles are used, and how often
doc.kesCheckReferences();                   // cross-references, contents and index that no longer agree with the text
doc.stories[0].kesVertical = true;          // vertical Japanese, in the English edition of InDesign too
doc.pages[0].kesExportWebP(new File(Folder.desktop + "/page-1.webp"));
doc.rectangles[0].kesShape("rose");         // the frame's path becomes a curve drawn by a formula
doc.rectangles[0].kesBendAlong(doc.ovals[0]);   // an item bent along a line, its shape kept
doc.kesExportPDF(File("C:/work/a.pdf"), { pageRange: "1-3" });   // a PDF with settings of its own
```

**Python as one of InDesign's own scripting languages.** A `.py` in the Scripts panel runs with a double-click, as a `.jsx` does, with InDesign's whole object model by the names ExtendScript uses. `app.doScript(source, ScriptLanguage.KES_PYTHON)` runs Python from ExtendScript, UXP and COM. Python 3.14 comes with the plug-in: nothing to install.

```python
import csv

doc = app.documents.add()
frame = doc.pages[0].textFrames.add(geometricBounds=[20, 20, 120, 190])
with open(r'C:\work\prices.csv', encoding='utf-8') as f:
    frame.contents = '\r'.join('\t'.join(row) for row in csv.reader(f))
frame.texts[0].convertToTable()
```

**XSLT 3.0, XQuery 3.1, and XML checked with its lines.** InDesign's own XSLT is 1.0.

```javascript
app.kesXSLT(File("C:/work/article.xml"), File("C:/work/article.xsl"), File("C:/work/article.html"));   // XSLT 3.0
app.kesXQuery(File("C:/work/article.xml"), "count(//fig)");   // XQuery 3.1 and XPath 3.1
app.kesValidateXML(File("C:/work/article.xml"));              // each fault, with its file and line
app.activeDocument.kesCompareXML(File("C:/work/article.xml"));   // what the XML made of this document has lost
```

`File` > `Import XML` takes a stylesheet of version 2.0 or 3.0 too, and finds the files of a DTD that is made of many (JATS, DocBook). These are in the download, not in this source: [what is not in it](#what-is-not-in-it).

## Use it

You do not have to build it. The plug-in made from this source is in the [download](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/releases) of **Kohaku MCP for Adobe InDesign**, the MCP server for Claude Code that is built on it - and it works **without that server, and without any AI**.

```text
KohakuMCPforInDesign-0.6.0.zip
  Win64_KohakuMCPforInDesign
    KohakuExtendScripting      this plug-in: the script functions and Python - works alone
    KohakuMCPforInDesign       the MCP server for Claude Code - needs the folder above
```

- **The script functions and Python only:** quit InDesign, and put the one folder `KohakuExtendScripting` into its `Plug-Ins` folder. The plug-in has no window and opens no door; its name and version stand under `Help` > `About Plug-Ins` > `Kohaku Plug-Ins`.
- **With the MCP server too:** put `Win64_KohakuMCPforInDesign` in whole.

This is a test version, before it goes to Adobe Exchange. It is free, and comes as is, without warranty (`LICENSE`). Run only scripts you trust: a Python script, like a `.jsx`, can do whatever a program on your PC can.

## The source

This is the source of version 0.6.0, open so that people without deep knowledge of programming can keep extending InDesign's scripting for as long as InDesign lasts, by asking an AI to do it. Take only the functions you want, change how they behave, and build them into a plug-in of your own. libwebp's sources in `third_party` keep their own license (`THIRD-PARTY-NOTICES.txt`).

### What is not in it

The download has all of these; a plug-in built from this source does not.

**Why they are not published.** These parts, like the rest, are written with great care not to infringe anyone's patent. Still, nobody can be sure of knowing every patent there is, and source code, once published, cannot be taken back. If one of these parts turned out to touch a patent after all, having published it could not be undone. So, to be on the safe side, their source stays closed.

- **The task start, and the comparison with it:** `app.kesTaskStart()`, `app.kesTaskEnd()`, `app.kesTaskChanges()`, `story.kesTaskStartContents`, and each document's own (`document.kesTaskStart()`, `kesTaskEnd()`, `kesTaskChanges()`, `kesTaskStories()`, `kesTaskLooks()`, `kesTaskCompare()`, `kesTaskPutBack()`, `kesTaskKeep()`, `kesTaskStartStamp`). The comparison is shared with another product, and is not published.
- **XSLT 3.0 and what else works with Kohaku XSLT**, which is not published: `app.kesXSLT()`, `app.kesXSLTMessages`, `app.kesXQuery()`, `app.kesValidateXML()`, `document.kesCompareXML()`, `document.kesXPath()`, `app.kesValidateFile()`, InDesign's XML import with a stylesheet of version 2.0 or later or with a DTD in many files, and its Export XML with such a stylesheet.
- **What reads a PDF:** `app.kesReadPDF()`, `app.kesComparePDF()`, `app.kesExportPDFPicture()`, `document.kesImportPDFComments()`, and `app.kesPDFPageCount()`, `app.kesPDFPageBoxes()`, `app.kesPDFSourcePages()` and `app.kesInflate()`, whose source was here up to 0.5.1. They stand on KohakuPDF, which is not published.
- **What reads a Word, Excel or PowerPoint file:** `app.kesReadOffice()`. It stands on KohakuOOXML, which is not published.
- **Music, signals and scores:** `app.kesPlayMusic()`, `app.kesStopMusic()`, `app.kesMusicPlaying`, `app.kesPlaySound()` and `page.kesPlaceMusic()`. They stand on KohakuMusic, which is not published.
- **In Python, what asks those readers:** `indesign.place_word()`, `indesign.take_word_changes()` and `indesign.pdf_links()`, and `indesign.compare_text()` and `indesign.show()` when they are given the path of a file of those kinds. Their source is here; without the readers they stop with an error.
- **The MCP server.** It is Kohaku MCP for Adobe InDesign's.

CPython is not in the repository either, but you can have it: `third_party/cpython/fetch.ps1` fetches it from python.org.

The comments were written while the plug-in was being made. Some name parts that are not published, or tell how something was measured.

### If you build on this code: two things InDesign reads by name
What you add to InDesign's scripting is also how InDesign writes and reads IDML files, snippets (`.idms`), InCopy files and libraries. Two things to know before you add to it:

- **An enumerator named as one of InDesign's own must take InDesign's code.** These files hold enumerator values by name (`"Wavy"`, `"None"`, `"Default"`), and InDesign turns a name into a code by looking it up among all the enumerators loaded - InDesign's and every plug-in's. If a plug-in gives one of InDesign's names a code of its own, which code the name means depends on which plug-ins are loaded, and InDesign can read its own files wrong. That is what this code did up to 0.3.6: ten enumerators had InDesign's names and their own codes. While the plug-in was loaded, values written "Unknown" in an IDML were refused; with other plug-ins loaded too, a condition in an IDML or a snippet was not made, and values written "Default" were refused. Among your own enumerators, too, keep one code for one name. Before you build, check every enumerator name in your `.fr` against InDesign's scripting type library (`Resources for Visual Basic.tlb`, in InDesign's Scripting Support folder): this repository's enumerators named as InDesign's are in `source/KESScriptingDefs.h`, with InDesign's codes.
- **A property you add to an object in a document is written into IDML.** InDesign writes every scripting property of a page item, a story, a font, a document... into an exported IDML file, whether or not anyone used it, and reads it back on opening - into a file that may go to someone without your plug-in. To keep one out and still have it in scripting, add a second `VersionedScriptElementInfo` resource whose context is `kINXScriptManagerBoss` and list it under a `Provider` of `kNotSupported`. InDesign's SDK describes this in `source/sdksamples/basicshape/BscShp.fr` ("the preferred approach going forward"); this repository does it in `source/KES.fr` (search for `kNotSupported`).
- To see what InDesign skipped reading a file - an unknown property, a value it does not take - this plug-in has `app.kesCheckFile(file)`: it reads the file and keeps nothing. The download has `app.kesValidateFile(file)` too, which checks the file as it is written against InDesign's own schema, without opening it.

### If you ship a plug-in built on this code: two requests
The MIT License asks only that the copyright notice and the licence text stay with the code. Beyond that, two requests - requests, not conditions:

- **Say where it came from.** In your plug-in's About box or its README: "Based on Kohaku Extend Scripting for Adobe InDesign by KohakuNekotarou".
- **Give it a name and IDs of its own.** Please do not ship it under the name Kohaku, and do not keep this plug-in's IDs: its plug-in prefix (registered with Adobe for this plug-in), the script IDs listed in `SCRIPT-IDS.md`, and the `kes` at the head of its script names. Two plug-ins with the same IDs or the same script names in one InDesign collide - yours and this one, in the same person's InDesign. Adobe registers a prefix of your own for you (the InDesign SDK's documentation says how).

## IDs registered with Adobe
So that no two plug-ins take the same, Adobe registers the numeric prefix of a plug-in's IDs and the four-character codes (ScriptIDs) of what it adds to InDesign's scripting. The list, with each one's state: `SCRIPT-IDS.md`.

## Questions, bugs and ideas
On Kohaku MCP for Adobe InDesign's [Discussions](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/discussions). A security problem: please report it privately, as that repository's [SECURITY.md](https://github.com/KohakuNekotarou/KohakuMCPforInDesign/blob/main/SECURITY.md) says.

## About

Designed and made by **KohakuNekotarou** with Anthropic's AI, **Claude (Claude Code)**. Up to 0.3.16 it was part of Kohaku MCP for Adobe InDesign, and published in that repository.
