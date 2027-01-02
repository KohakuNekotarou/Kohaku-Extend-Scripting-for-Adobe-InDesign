//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - a book's references, contents and index against its text.
//  What and why: KESCheckReferences.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IExtendScriptUtils.h"		// RunScriptInEngine
#include "IScript.h"
#include "IScriptRequestData.h"

#include "ErrorUtils.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"			// p_Arguments - what a script reads as arguments[n]
#include "Utils.h"

#include "KESCheckReferences.h"
#include "KESScriptingDefs.h"		// p_KESKeepLines

namespace
{
/** The script: arguments[0] the book or the document, arguments[1] whether to make it agree, arguments[2] the lines of a contents
	whose words stay as they were typed by hand (0: none). In pieces: a literal is 16,380 characters at most. */
const char* const kScript =
R"KJS((function (HOLDER, UPDATE, KEEP) {
function U(n) { return String.fromCharCode(n); }
var SPACES = new RegExp("[\\t\\n\\r" + U(0x2028) + U(0x2029) + U(0xA0) + U(0x2002) + "-" + U(0x200A) + U(0x3000) + "]+", "g");
var MARKS = new RegExp("[\\x00-\\x08\\x0B-\\x1F" + U(0xAD) + U(0x200B) + "-" + U(0x200D) + U(0x2060) + U(0xFEFF) + U(0xFFFC) + "]+", "g");
var DASHES = new RegExp("[-~" + U(0x2013) + U(0x2014) + U(0x301C) + "]");
var LETTER = "0-9A-Za-z" + U(0xC0) + "-" + U(0x24F) + U(0x3041) + "-" + U(0x9FFF);
function tidy(s) { return String(s).replace(SPACES, " ").replace(MARKS, "").replace(/ {2,}/g, " ").replace(/^ +| +$/g, ""); }
function each(c) { return c.length ? c.everyItem().getElements() : []; }
function firstPage(t) { try { var f = t.parentTextFrames; if (f && f.length) { var p = f[0].parentPage; if (p) return p.name; } } catch (e) {} return ""; }
function clip(s) { return (s.length > 60) ? s.substr(0, 60) + "..." : s; }
var isBook = HOLDER.constructor.name == "Book", rows = [], notes = [], lost = [], stale = null, worded = [];
function say(kind, ch, page, what, now, should) { rows.push([kind, ch ? ch.name : "", String(page), what, now, should]); }
function query(d, sql) {
	var out = [];
	for (var from = 0; ; from += 15000) {
		var r = d.kesQuery(sql + " limit 15000 offset " + from);
		for (var i = 1; i < r.length; i++) out.push(r[i]);
		if (r.length < 15001) return out;
	}
}
function numberOf(ch, p) {
	if (p[1] != "Story") return "";
	if (p.number === undefined) { try { p.number = tidy(ch.doc.stories.itemByID(p[0]).paragraphs[p[2]].bulletsAndNumberingResultText); } catch (e) { p.number = ""; } }
	return p.number;
}
function note(ch, page, what) { notes.push(["read", ch ? ch.name : "", String(page), what, "", ""]); }
// A paragraph style as a contents entry names it: "Group:Style" of one in a group.
function pathOf(style) {
	var path = style.name;
	for (var g = style.parent; g && g.constructor.name == "ParagraphStyleGroup"; g = g.parent) path = g.name + ":" + path;
	return path;
}
function styleOf(ch, p) {
	if (!ch.paths) {
		ch.paths = {};
		if (ch.doc.paragraphStyleGroups.length) for (var all = ch.doc.allParagraphStyles, i = 0; i < all.length; i++) { if (!ch.paths[all[i].name]) ch.paths[all[i].name] = []; ch.paths[all[i].name].push(pathOf(all[i])); }
	}
	var some = ch.paths[p[5]];
	if (!some) return p[5];
	if (some.length > 1 && p.path === undefined && p[1] == "Story") try { p.path = pathOf(ch.doc.stories.itemByID(p[0]).paragraphs[p[2]].appliedParagraphStyle); } catch (e) {}
	return p.path || some[0];
}
function made(ch, p) { var k = ch.kinds[p[0]]; return k == "TOC_STORY" || k == "INDEXING_STORY"; }
var CAPTIONS = new RegExp("caption|figure|table|" + U(0x56F3) + "|" + U(0x8868) + "|" + U(0x30AD) + U(0x30E3) + U(0x30D7), "i");
function captionNumber(ch, p) { return (p[1] == "Story" && CAPTIONS.test(p[5])) ? numberOf(ch, p) : ""; }

// The chapters' documents: the open ones, and - to be read - the others opened here with no window, and closed again.
function chaptersOf(toRead, opened, shut) {
	var chapters = [];
	if (isBook) {
		var bc = each(HOLDER.bookContents);
		for (var i = 0; i < bc.length; i++) {
			var path = bc[i].fullName, d = null;
			for (var j = 0; j < app.documents.length && !d; j++) { var o = app.documents[j]; if (o.saved && o.fullName.fsName == path.fsName) d = app.documents.itemByID(o.id); }
			if (!d && !toRead) { shut.push(bc[i].name); continue; }
			if (!d) {
				if (!path.exists) { say("chapter", {name: bc[i].name}, "", "its file is not there", path.fsName, ""); continue; }
				try { d = app.open(path, false); d = app.documents.itemByID(d.id); opened.push(d); } catch (e) { say("chapter", {name: bc[i].name}, "", "could not be opened to be read", e.message, ""); continue; }
			}
			chapters.push({doc: d, name: d.name});
		}
	} else chapters.push({doc: HOLDER, name: HOLDER.name});
	lost = rows;
	return chapters;
}

// Fills rows (what does not agree), notes (what was compared) and stale (the references, contents and indexes to be made again).
function read(chapters) {
	rows = lost.slice(0);
	notes = [];
	stale = {refs: [], toc: [], index: []};
	worded = [];
	// ---- what the chapters hold
	var pageOf = {};
	for (var c = 0; c < chapters.length; c++) {
		var ch = chapters[c], d = ch.doc;
		ch.kinds = {};
		ch.live = {};
		var ks = query(d, "select id, kind from stories");
		for (var i = 0; i < ks.length; i++) ch.kinds[ks[i][0]] = String(ks[i][1]);
		var pn = d.pages.everyItem().name;
		if (!(pn instanceof Array)) pn = [pn];
		for (var i = 0; i < pn.length; i++) {
			if (pageOf[pn[i]] && pageOf[pn[i]] != ch.name) say("pages", ch, pn[i], "a page of this number is in " + pageOf[pn[i]] + " too", pn[i], "");
			else pageOf[pn[i]] = ch.name;
		}
	}
	// ---- the numbers its pages print (page.kesPrintedName), where they are not the pages' own: a chapter the book started on the next odd or even
	//      page with no blank page added prints on from the chapter before; a hidden spread's pages print none and are not counted.
	for (var c = 0, hides = false; c < chapters.length; c++) {
		var own = [].concat(chapters[c].doc.pages.everyItem().name), out = [].concat(chapters[c].doc.pages.everyItem().kesPrintedName);
		for (var i = 0, told = false; i < own.length; i++) {
			if (out[i] == "#") {
				hides = true;
				told = false;
				say("hidden", chapters[c], own[i], "on a hidden spread: in no print and no PDF", "", "");
			} else if (out[i] == own[i]) told = false;
			else if (!told) {
				told = true;
				say(hides ? "hidden" : "printed", chapters[c], own[i], "its automatic page number prints " + out[i] + ", and so on from there", out[i], own[i]);
			}
		}
	}
	// Every paragraph is asked for where a contents or an index is held against them. Without one, those alone that can be a caption or
	// name a page, a figure, a table; and how many paragraphs each style has, which tells a caption's style (a table of 18,000 cells took 9 s).
	var every = isBook;
	for (var c = 0; c < chapters.length && !every; c++) {
		for (var sid in chapters[c].kinds) if (chapters[c].kinds[sid] == "TOC_STORY" || chapters[c].kinds[sid] == "INDEXING_STORY") every = true;
		for (var s = 0, ts = chapters[c].doc.tocStyles; s < ts.length && !every; s++) every = ts[s].kesStories.length > 0;
	}
	for (var c = 0; c < chapters.length; c++) {
		var ch = chapters[c], some = "", names = ["page", "p.", "section", "chapter", "fig", "table", U(0x56F3), U(0x8868), U(0x30DA) + U(0x30FC) + U(0x30B8), U(0x9801)];
		for (var i = 0; i < names.length; i++) some += (i ? " or " : " where ") + "contents like '%" + names[i] + "%'";
		for (var i = 0, w = ["caption", "figure", "table", U(0x56F3), U(0x8868), U(0x30AD) + U(0x30E3) + U(0x30D7)]; i < w.length; i++) some += " or style like '%" + w[i] + "%'";
		ch.paras = query(ch.doc, "select story, part, n, start, length, style, page, contents, part_id from paragraphs" + (every ? "" : some) + " order by story, part, part_id, n");
		for (var i = 1, none = "160,12288,65279,65532"; i <= 32; i++) none += "," + i;		// (spaces, and the marks InDesign puts in the text: a table's, a page number's)
		ch.counts = every ? null : query(ch.doc, "select style, count(*) from paragraphs where trim(contents, char(" + none + ")) <> '' group by style");
	}

)KJS"
R"KJS(	// ---- the cross-references
	// What a reference's format asks of the paragraph it goes to and the paragraph has not: a number of one with none, the words of an
	//  empty one - the reference is up to date and reads "see  (page 5)". (h: its hyperlink. "" when nothing is missing.)
	var asks = {};
	function lacks(x, h) {
		var f = x.appliedFormat, key = f.parent.id + "/" + f.id, a = asks[key];
		if (!a) {
			a = asks[key] = { number: false, words: false, alone: false };
			for (var b = 0; b < f.buildingBlocks.length; b++) {
				var kind = f.buildingBlocks[b].blockType;
				if (kind == BuildingBlockTypes.PARAGRAPH_NUMBER_BUILDING_BLOCK) { a.number = true; a.alone = b + 1 == f.buildingBlocks.length || f.buildingBlocks[b + 1].blockType != BuildingBlockTypes.PARAGRAPH_TEXT_BUILDING_BLOCK; }
				if (kind == BuildingBlockTypes.PARAGRAPH_TEXT_BUILDING_BLOCK || kind == BuildingBlockTypes.FULL_PARAGRAPH_BUILDING_BLOCK) a.words = true;
			}
		}
		if (!a.number && !a.words) return "";
		var p = h.destination.destinationText.paragraphs[0], words = tidy(p.contents);
		// (A list paragraph whose number reads "" is overset, or not composed: not one without a number.)
		if (a.number && p.bulletsAndNumberingListType == ListType.NO_LIST) return "it asks for the number of a paragraph that has none" + (words ? ": \"" + clip(words) + "\"" : ", an empty one");
		// (InDesign leaves off the tab, the em space or the ". " a numbering ends with, and keeps a full-width space. Said once of a style.)
		var style = p.appliedParagraphStyle;
		if (a.alone && !asks["wide" + style.id] && /\u3000$/.test(p.bulletsAndNumberingResultText)) {
			asks["wide" + style.id] = true;
			return "its number brings the full-width space the numbering of \"" + style.name + "\" ends with, a gap after the number: ^m (an em space) at the end of that style's numberingExpression is left off";
		}
		return (a.words && words == "") ? "it asks for the words of a paragraph that has none" : "";
	}
	var unread = 0, xrefs = 0;
	for (var c = 0; c < chapters.length; c++) {
		var ch = chapters[c], xs = each(ch.doc.crossReferenceSources), links = {};
		if (xs.length) for (var hs = each(ch.doc.hyperlinks), i = 0; i < hs.length; i++) try { links[hs[i].source.id] = hs[i]; } catch (e) {}
		xrefs += xs.length;
		for (var i = 0; i < xs.length; i++) {
			var x = xs[i], t = null, st = "", od = false, now = "", should = "";
			try { t = x.sourceText; now = tidy(t.contents.replace(/\x18/g, "#")); var sid = t.parentStory.id; if (!ch.live[sid]) ch.live[sid] = []; ch.live[sid].push([t.index, t.index + t.length]); } catch (e) {}
			try { st = String(x.kesDestinationState).toLowerCase().replace(/_/g, " "); } catch (e) {}
			try { od = x.kesOutOfDate === true; } catch (e) {}
			try { should = tidy(x.kesUpdatedContents); } catch (e) {}
			if (od) stale.refs.push(x);
			if (st == "missing" || st == "deleted") { say("reference", ch, t ? firstPage(t) : "", "it goes to nothing: its destination is " + st, now, ""); continue; }
			if (should == "" && now != "") { unread++; if (!od) continue; }
			if (od) say("reference", ch, t ? firstPage(t) : "", "it is out of date" + (should == "" ? " by InDesign's own mark - the document it goes to is not open, so what it should say is not known" : ""), now, should);
			else try { var less = lacks(x, links[x.id]); if (less) say("reference wording", ch, firstPage(t), less, now, ""); } catch (e) {}
		}
	}

	if (xrefs) note(null, "", xrefs + " cross-reference(s) read" + (unread ? " - " + unread + " go to a document that is not open (none of these chapters): their page and their words were not compared" : ""));

	// ---- the contents and the lists of figures
	function pair(want, have, test, then) {
		for (var a = 0; a < want.length; a++) for (var b = 0; b < have.length && !want[a].met; b++) if (!have[b].met && test(want[a], have[b], a, b)) { want[a].met = b + 1; have[b].met = true; if (then) then(want[a], have[b]); }
	}
	function line(l) { return tidy(l.says + " " + (l.page || "")); }
	// What a line of a contents gives as the page of an entry - "" for none, null when it is not that entry's line.
	function pageIn(h, says) {
		var rest, bare = h.says == says;
		if (bare || !h.how || h.how.page == "NONE") return bare ? "" : null;
		if (h.how.page == "BEFORE_ENTRY") {
			if (h.says.length <= says.length || h.says.substr(h.says.length - says.length) != says) return null;
			rest = h.says.substr(0, h.says.length - says.length);
			if (h.how.sep != "" && tidy(rest).substr(-h.how.sep.length) == h.how.sep) return tidy(tidy(rest).slice(0, -h.how.sep.length));
			bare = / $/.test(rest);
		} else {
			if (h.says.indexOf(says) != 0) return null;
			rest = h.says.substr(says.length);
			if (h.how.sep != "" && tidy(rest).indexOf(h.how.sep) == 0) return tidy(tidy(rest).substr(h.how.sep.length));
			bare = /^ /.test(rest);
		}
		rest = tidy(rest);
		// (With nothing between them the entry's own last letters are no page: a number, or a page there is.)
		return ((bare && rest.indexOf(" ") < 0) || /^[0-9]+$/.test(rest) || pageOf[rest] !== undefined) ? rest : null;
	}
	function pageFor(h, w) { for (var i = 0; i < w.forms.length; i++) { var pg = pageIn(h, w.forms[i]); if (pg !== null) return pg; } return null; }
	// Whether a contents leaves a paragraph out as hidden: its layer is (one in a hidden frame on a layer that shows is in - measured).
	function hidden(ch, p) {
		try { var s = ch.doc.stories.itemByID(p[0]), f = (p[1] == "Story") ? s.paragraphs[p[2]].parentTextFrames[0] : s.textContainers[0]; var shown = f.itemLayer.visible; return shown === false; } catch (e) { return false; }
	}
	for (var c = 0; c < chapters.length; c++) {
		var ch = chapters[c];
		var seen = ch.seen = {};
		for (var s = 0; s < ch.doc.tocStyles.length; s++) {
		var style = ch.doc.tocStyles[s], placed = style.kesStories, en = placed.length ? each(style.tocStyleEntries) : [];
		for (var z = 0; z < placed.length; z++) {
			var sid = String(placed[z].id), paras = [], to = {}, from = {}, want = [], have = [], title = tidy(style.title);
			ch.kinds[sid] = "TOC_STORY";
			for (var k = 0; k < ch.paras.length; k++) if (String(ch.paras[k][0]) == sid && ch.paras[k][1] == "Story" && tidy(ch.paras[k][7]) != "") paras.push(ch.paras[k]);
			if (!paras.length) continue;
			seen[sid] = true;
			if (!isBook && style.includeBookDocuments) { note(ch, paras[0][6], "contents \"" + style.name + "\": made of a whole book - ask the book"); continue; }
			var before = rows.length, numbers = String(style.numberedParagraphs), whole = isBook && style.includeBookDocuments;
			if (style.runIn) { note(ch, paras[0][6], "contents \"" + style.name + "\": its entries run in one paragraph - not compared"); continue; }
			for (var k = 0; k < en.length; k++) {
				var f = en[k].formatStyle, fn = (f && f.name) ? pathOf(f) : en[k].name;	// ("[Same Style]", a string)
				from[en[k].name] = true;
				if (!to[fn]) to[fn] = {from: {}, page: String(en[k].pageNumberPosition), sep: tidy(String(en[k].separator).replace(/\^[a-zA-Z>_|]/g, " "))};
				to[fn].from[en[k].name] = true;
			}
			for (var q = 0; q < chapters.length; q++) {
				var src = chapters[q];
				if (!whole && src !== ch) continue;
				for (var k = 0; k < src.paras.length; k++) {
					var p = src.paras[k];
					// (the heading of the index is a line of a contents as any other; what a contents wrote is not)
					if (src.kinds[p[0]] == "TOC_STORY" || !from[styleOf(src, p)] || p[6] == null || String(p[6]) == "NOTHING") continue;
					var text = tidy(p[7]), num = numberOf(src, p), full = tidy(num + " " + text), joined = String(p[7]).replace(/\n/g, "");
					if (text == "" || (!style.includeHidden && hidden(src, p))) continue;
					// (Set to leave the numbers out, or to give them alone, a contents made by a script has the whole line all the same - measured.)
					var w = {says: full, forms: [full, tidy(num + " " + joined)], page: String(p[6]), style: styleOf(src, p), ch: src};
					if (num != "" && numbers != "INCLUDE_FULL_PARAGRAPH") w.forms.push(text, tidy(joined));
					if (num != "" && numbers == "INCLUDE_NUMBERS_ONLY") w.forms.push(num);
					want.push(w);
				}
			}
			for (var k = 0; k < paras.length; k++) {
				var p = paras[k], e = to[styleOf(ch, p)], text = tidy(p[7]);
				if (e || text != title) have.push({says: text, at: p[6], from: e ? e.from : null, how: e, raw: String(p[7])});
			}
			pair(want, have, function (w, h) { var pg = pageFor(h, w); return pg === w.page || (pg === "" && (!h.how || h.how.page == "NONE")); });
			pair(want, have, function (w, h) { return pageFor(h, w) !== null; }, function (w, h) { say("contents", ch, h.at, "\"" + clip(w.says) + "\": its page", pageFor(h, w), w.page); });
			// (Lines whose words differ are the text's own where as many stand between the same two lines there as here.)
			for (var a = 0; a < want.length; a++) {
				if (want[a].met) continue;
				var upto = a;
				while (upto + 1 < want.length && !want[upto + 1].met) upto++;
				var b0 = a > 0 ? want[a - 1].met : 0, b1 = upto + 1 < want.length ? want[upto + 1].met - 1 : have.length, same = b1 - b0 == upto - a + 1;
				for (var k = 0; k <= upto - a && same; k++) same = !have[b0 + k].met && !!have[b0 + k].from && have[b0 + k].from[want[a + k].style] === true;
				for (var k = 0; k <= upto - a && same; k++) {
					var w = want[a + k], h = have[b0 + k];
					w.met = b0 + k + 1;
					h.met = true;
					worded.push({ch: ch, sid: sid, style: style, how: h.how, raw: h.raw, words: line(h), says: w.says});
					say("contents", ch, h.at, "the line is not what the text says", line(h), line(w));
				}
				a = upto;
			}
			for (var a = 0; a < want.length; a++) if (!want[a].met) say("contents", ch, paras[0][6], "left out: a " + want[a].style.replace(/^.*:/, "") + " on p." + want[a].page + " of " + want[a].ch.name, "", line(want[a]));
			for (var b = 0; b < have.length; b++) if (!have[b].met) say("contents", ch, have[b].at, "nothing in the text says it", line(have[b]), "");
			if (rows.length > before) stale.toc.push([ch.doc, style]);
			note(ch, paras[0][6], "contents \"" + style.name + "\": " + have.length + " line(s) against " + want.length + " paragraph(s) of the text" + (whole ? " of the whole book" : "") + (rows.length > before ? "" : " - all agree"));
		}
		}
	}

	for (var c = 0; c < chapters.length; c++) for (var sid in chapters[c].kinds) if (chapters[c].kinds[sid] == "TOC_STORY" && !chapters[c].seen[sid]) note(chapters[c], "", "a contents story (story " + sid + ") that no table of contents style of the document made - not compared");

)KJS"
R"KJS(	// ---- the index
	var topics = {}, order = [], markers = 0, indexed = false, pageAt = {}, prefixes = [""], count = 0, roman = false;
	for (var pg in pageOf) {
		var ahead = pg.replace(/[0-9A-Za-z]+$/, "");
		pageAt[pg] = count++;
		if (/^[ivxlcdmIVXLCDM]+$/.test(pg.substr(ahead.length))) roman = true;
		for (var i = 0; i < prefixes.length && prefixes[i] != ahead; i++) {}
		if (i == prefixes.length) prefixes.push(ahead);
	}
	prefixes.sort(function (a, b) { return b.length - a.length; });
	// The page numbers in a line: [[as said, where it begins, where it ends], ...].
	function pagesSaid(s) {
		var out = [];
		for (var i = 0; i < s.length; ) {
			var got = null;
			if (i == 0 || !/[0-9A-Za-z]/.test(s.charAt(i - 1))) for (var x = 0; x < prefixes.length && !got; x++) {
				if (s.substr(i, prefixes[x].length) != prefixes[x]) continue;
				var from = i + prefixes[x].length, to = from;
				while (to < s.length && /[0-9A-Za-z]/.test(s.charAt(to))) to++;
				var run = s.substring(from, to), whole = prefixes[x] + run;
				if (run != "" && (/^[0-9]+$/.test(run) || pageOf[whole] !== undefined || (roman && /^m*(c[md]|d?c*)(x[cl]|l?x*)(i[xv]|v?i*)$/i.test(run)))) got = [whole, i, to];
			}
			if (got) { out.push(got); i = got[2]; } else i++;
		}
		return out;
	}
	function gather(ch, list, above) {
		for (var i = 0; i < list.length; i++) {
			var t = list[i], name = tidy(t.name), key = above + "\t" + name.toLowerCase(), refs = each(t.pageReferences);
			if (!topics[key]) { topics[key] = {name: name, low: name.toLowerCase(), path: (above ? topics[above].path + " > " : "") + name, above: above, pages: {}, n: 0, sees: false}; order.push(key); var one = topics[key].low.charAt(0); if (!byFirst["_" + one]) byFirst["_" + one] = []; byFirst["_" + one].push(key); }
			if (t.crossReferences.length) topics[key].sees = true;
			for (var r = 0; r < refs.length; r++) {
				var pg = "", type = String(refs[r].pageReferenceType), out = false;
				if (type == "SUPPRESS_PAGE_NUMBERS") continue;
				try { var at = refs[r].sourceText; pg = firstPage(at); out = !hiddenToo && !at.parentTextFrames[0].itemLayer.visible; } catch (e) {}
				markers++;
				if (pg == "" || out) continue;
				topics[key].pages[pg] = true;
				topics[key].n++;
			}
			gather(ch, each(t.topics), key);
		}
	}
	var hiddenToo = false, sources = [], byFirst = {};
	for (var c = 0; c < chapters.length; c++) { sources.push(each(chapters[c].doc.indexes)); if (sources[c].length && chapters[c].doc.indexGenerationOptions.includeHiddenEntries) hiddenToo = true; }
	for (var c = 0; c < chapters.length; c++) for (var i = 0; i < sources[c].length; i++) gather(chapters[c], each(sources[c][i].topics), "");
	var LETTERS = new RegExp("[A-Za-z" + U(0xC0) + "-" + U(0x24F) + U(0x3041) + "-" + U(0x9FFF) + "]"), WORD = new RegExp("[" + LETTER + "]");
	for (var c = 0; c < chapters.length; c++) {
		var ch = chapters[c], lines = [], how = ch.doc.indexGenerationOptions, heads = "";
		try { heads = how.sectionHeadingStyle.name; } catch (e) {}
		for (var k = 0; k < ch.paras.length; k++) if (ch.kinds[ch.paras[k][0]] == "INDEXING_STORY" && tidy(ch.paras[k][7]) != "" && ch.paras[k][5] != heads) lines.push({text: tidy(ch.paras[k][7]), at: ch.paras[k][6]});
		if (!lines.length) continue;
		indexed = true;
		if (!isBook && how.includeBookDocuments) { note(ch, lines[0].at, "index: made of a whole book - ask the book"); continue; }
		if (String(how.indexFormat) == "RUNIN_FORMAT") { note(ch, lines[0].at, "index: its subtopics run in one paragraph - not compared"); continue; }
		var before = rows.length, met = {}, trail = "", between = tidy(String(how.pageRangeSeparator).replace(/\^[=_]/g, "-").replace(/\^./g, " ")), words = [how.followingTopicSeparator, how.betweenPageNumbersSeparator, how.pageRangeSeparator, how.entryEndSeparator];
		// What is left of a line past its topic's name and its pages: letters there are another topic's name, or "See ...".
		function lettersIn(rest) {
			for (var g = 0; g < words.length; g++) { var one = tidy(String(words[g]).replace(/\^./g, " ")); if (LETTERS.test(one)) rest = rest.split(one).join(" "); }
			return LETTERS.test(rest);
		}
		function others(rest, said) {
			for (var g = said.length - 1; g >= 0; g--) rest = rest.substr(0, said[g][1]) + " " + rest.substr(said[g][2]);
			return lettersIn(rest);
		}
		for (var k = 0; k < lines.length; k++) {
			var best = null, l = lines[k], low = l.text.toLowerCase(), some = byFirst["_" + low.charAt(0)] || [];
			for (var o = 0; o < some.length; o++) {
				var T = topics[some[o]], size = T.name.length;
				if (met[some[o]] || (best && size < topics[best].name.length) || low.substr(0, size) != T.low || WORD.test(low.charAt(size))) continue;
				var rest = l.text.substr(size), said = pagesSaid(rest);
				if (!T.sees && others(rest, said)) continue;
				// (Two topics of one name: the one under the line above.)
				if (best && size == topics[best].name.length && !(trail.indexOf(T.above) == 0 && T.above.length > topics[best].above.length)) continue;
				best = some[o];
				l.rest = rest;
				l.said = said;
			}
			if (!best) continue;
			met[best] = l;
			l.met = true;
			trail = best;
		}
		for (var o = 0; o < order.length; o++) {
			var T = topics[order[o]], l = met[order[o]], pages = [], read = {}, starts = [], given = [], bad = false;
			for (var pg in T.pages) pages.push(pg);
			pages.sort(function (a, b) { return pageAt[a] - pageAt[b]; });
			if (!l) { if (T.n) say("index", ch, lines[0].at, "left out: \"" + T.path + "\"", "", pages.join(", ")); continue; }
			var said = l.said;
			for (var g = 0; g < said.length; g++) {
				var gap = tidy(l.rest.substring(g ? said[g - 1][2] : 0, said[g][1])).replace(DASHES, "-"), one = said[g][0];
				if (T.sees && lettersIn(gap)) break;		// the topic it sends to
				read[one] = true;
				if (g && (gap == "-" || (gap != "" && gap == between))) {
					// a range: its first page is the marker's, and the pages between are said too
					given[given.length - 1] += "-" + one;
					for (var pg in pageAt) if (pageAt[pg] > pageAt[said[g - 1][0]] && pageAt[pg] < pageAt[one]) read[pg] = true;
				} else { starts.push(one); given.push(one); }
			}
			for (var g = 0; g < starts.length; g++) if (!T.pages[starts[g]]) bad = true;
			for (var pg in T.pages) if (!read[pg]) bad = true;
			if (bad) say("index", ch, l.at, "\"" + T.path + "\": its pages", given.join(", "), pages.join(", "));
		}
		for (var k = 0; k < lines.length; k++) if (!lines[k].met && pagesSaid(lines[k].text).length) say("index", ch, lines[k].at, "no index marker says it", lines[k].text, "");
		if (rows.length > before) stale.index.push(ch.doc);
		var numbered = 0;
		for (var k = 0; k < lines.length; k++) if (lines[k].met ? lines[k].said.length : /[0-9]/.test(lines[k].text)) numbered++;
		note(ch, lines[0].at, "index: " + numbered + " line(s) with pages against " + markers + " marker(s)");
	}
	if (markers && !indexed) note(null, "", markers + " index marker(s), and no index made of them");

	// ---- the numbers of the captions, and references typed by hand
	var WIDE = "0-9" + U(0xFF10) + "-" + U(0xFF19), GAP = "[ " + U(0xA0) + U(0x3000) + "]*", ZU = U(0x56F3), HYO = U(0x8868);
	var PAGE_JA = "(?:" + U(0x30DA) + U(0x30FC) + U(0x30B8) + "|" + U(0x9801) + ")";
	// (Patterns of their own, not one with "|" between them: ExtendScript finds bare digits with "(a)|((?:b|c)[0-9]+)" - measured.)
	var TYPED = [new RegExp("\\b(?:pages?|pp?\\.|sections?|chapters?|fig\\.|figures?|tables?)" + GAP + "[0-9]+(?:[.\\-][0-9]+)*", "gi"),
		new RegExp("[" + WIDE + "]+" + GAP + PAGE_JA, "g"), new RegExp("(?:" + ZU + "|" + HYO + ")" + GAP + "[" + WIDE + "]+", "g")];
	// A number that was never filled in: "Figure ??" - two marks or more, one being a question's end; in Japanese one circle does.
	var MARKS = "?#_" + U(0xFF1F) + U(0xFF03) + U(0xFF3F), CIRCLE = "[" + U(0x25CB) + U(0x25CF) + U(0x25EF) + U(0x3007) + "]";
	var BLANK = [new RegExp("\\b(?:pages?|pp?\\.|sections?|chapters?|fig\\.|figures?|tables?)" + GAP + "[" + MARKS + "]{2,}", "gi"),
		new RegExp("(?:" + ZU + "|" + HYO + ")" + GAP + "[" + MARKS + "]{2,}", "g"), new RegExp("(?:" + ZU + "|" + HYO + ")" + GAP + CIRCLE, "g"), new RegExp(CIRCLE + GAP + PAGE_JA, "g")];
	// "300 pages" in Japanese is written as "page 300" is: a reference is one that says to look.
	var LOOK = new RegExp("[" + U(0x53C2) + U(0x7167) + U(0x898B) + U(0x89A7) + U(0x793A) + U(0x2192) + U(0x21D2) + U(0x261E) + "]");
	var LABEL = new RegExp("^(figure|fig\\.|table|" + ZU + "|" + HYO + ")" + GAP + "([" + WIDE + "]+)", "i"), words = {figure: "f", "fig.": "f", figures: "f", table: "t", tables: "t"};
	words[ZU] = "f";
	words[HYO] = "t";
	function digits(s) { return s.replace(new RegExp("[" + U(0xFF10) + "-" + U(0xFF19) + "]", "g"), function (d) { return String(d.charCodeAt(0) - 0xFF10); }); }
	function noPage(p) { return p[6] == null || String(p[6]) == "NOTHING"; }
	// The number a paragraph begins with after "Figure" or "Table": [its words, "f" or "t", the number]; null for none, and for "Figure 2.1".
	function label(head) {
		var m = LABEL.exec(head);
		return (m && !/^[.\-]?[0-9]/.test(head.substr(m[0].length))) ? [m[1], words[m[1].toLowerCase()], parseInt(digits(m[2]), 10)] : null;
	}
	// (Asked first of every paragraph, one short question: the patterns above are nine, and a table of 18,000 cells held them for 9 s.)
	var MAY_LABEL = new RegExp("^[\\s\\x00-\\x1F" + U(0xAD) + U(0x200B) + "-" + U(0x200D) + U(0x2060) + U(0xFEFF) + U(0xFFFC) + "]*(?:fig|table|" + ZU + "|" + HYO + ")", "i"), ANYTHING = /[^\s\x00-\x1F]/;
	var MAY_NAME = new RegExp("page|pp?\\.|section|chapter|fig|table|" + ZU + "|" + HYO + "|" + U(0x30DA) + U(0x30FC) + U(0x30B8) + "|" + U(0x9801), "i");
	// A caption's style: one named so, or one whose paragraphs begin so ("Figure 3 shows ..." in the text is no caption).
	var styles = {}, captions = {}, groups = {}, typed = [];
	for (var c = 0; c < chapters.length; c++) for (var k = 0; chapters[c].counts && k < chapters[c].counts.length; k++) {
		var n = chapters[c].counts[k];
		if (!styles[n[0]]) styles[n[0]] = [0, 0, CAPTIONS.test(n[0])];
		styles[n[0]][0] += n[1];
	}
	for (var c = 0; c < chapters.length; c++) for (var k = 0; k < chapters[c].paras.length; k++) {
		var ch = chapters[c], p = ch.paras[k], one = ch.counts ? 0 : 1;
		if (!ANYTHING.test(p[7]) || made(ch, p)) continue;
		if (!styles[p[5]]) styles[p[5]] = [0, 0, CAPTIONS.test(p[5])];
		if (!styles[p[5]][2] && !MAY_LABEL.test(p[7])) { styles[p[5]][0] += one; continue; }
		if (tidy(p[7]) == "") continue;
		styles[p[5]][0] += one;
		p.label = label(tidy(captionNumber(ch, p) + " " + p[7]));
		if (p.label) styles[p[5]][1]++;
	}
	function isCaption(p) { return !!p.label && (CAPTIONS.test(p[5]) || styles[p[5]][1] >= 0.8 * styles[p[5]][0]); }
	for (var c = 0; c < chapters.length; c++) for (var k = 0; k < chapters[c].paras.length; k++) {
		var ch = chapters[c], p = ch.paras[k];
		if (!p.label || !isCaption(p) || noPage(p)) continue;
		captions[p.label[1] + p.label[2]] = true;
		if (!groups[p.label[1]]) groups[p.label[1]] = [];
		groups[p.label[1]].push({n: p.label[2], word: p.label[0], at: pageAt[String(p[6])], page: p[6], ch: ch, head: clip(tidy(captionNumber(ch, p) + " " + p[7]))});
	}
	for (var g in groups) {
		var firsts = 0, sets = {}, seenIn = {};
		for (var i = 0; i < groups[g].length; i++) if (groups[g][i].n == 1 && !seenIn[groups[g][i].ch.name]) { seenIn[groups[g][i].ch.name] = true; firsts++; }
		for (var i = 0; i < groups[g].length; i++) { var e = groups[g][i], sk = firsts > 1 ? "\t" + e.ch.name : "\t"; if (!sets[sk]) sets[sk] = []; sets[sk].push(e); }
		for (var sk in sets) {
			var set = sets[sk], taken = {}, top = null;
			set.sort(function (a, b) { return a.n - b.n || a.at - b.at; });
			for (var i = 0; i < set.length; i++) {
				var e = set[i], last = i ? set[i - 1] : null;
				if (last && last.n == e.n) say("number", e.ch, e.page, "\"" + e.head + "\": the number is given twice, on p." + last.page + " too", e.word + " " + e.n, "");
				else if (last && e.n > last.n + 1) say("number", e.ch, e.page, "\"" + e.head + "\": none has the number before it", e.word + " " + e.n, e.word + " " + (last.n + 1));
				if (top && e.at < top.at && e.n > top.n) say("number", e.ch, e.page, "\"" + e.head + "\" stands before " + top.word + " " + top.n + " (p." + top.page + ")", e.word + " " + e.n, "");
				if (!top || e.at > top.at) top = e;
			}
		}
	}
	for (var c = 0; c < chapters.length; c++) {
		var ch = chapters[c];
		for (var k = 0; k < ch.paras.length; k++) {
			var p = ch.paras[k], m, raw = String(p[7]);
			if (!MAY_NAME.test(raw) || made(ch, p) || noPage(p)) continue;
			for (var y = 0; y < BLANK.length; y++) for (BLANK[y].lastIndex = 0; (m = BLANK[y].exec(raw)) != null; )
				say("typed to nothing", ch, p[6], "its number was never filled in: ..." + tidy(raw.substr(Math.max(0, m.index - 24), m[0].length + 40)) + "...", tidy(m[0]), "");
			for (var y = 0; y < TYPED.length; y++) for (TYPED[y].lastIndex = 0; (m = TYPED[y].exec(raw)) != null; ) {
				// (A caption's own number, a heading's.)
				if (tidy(raw.substr(0, m.index)) == "" && (!p.label || isCaption(p))) continue;
				if (y == 1 && !LOOK.test(raw.substr(Math.max(0, m.index - 3), 3) + raw.substr(m.index + m[0].length, 10))) continue;
				var a = p[3] + m.index, b = a + m[0].length, live = false, L = (p[1] == "Story" && ch.live[p[0]]) ? ch.live[p[0]] : [];
				for (var q = 0; q < L.length && !live; q++) live = a < L[q][1] && b > L[q][0];
				if (live) continue;
				// "section 3.2 on page 47" is one place, said once.
				var last = typed.length ? typed[typed.length - 1] : null, end = m.index + m[0].length;
				if (last && last.p === p && last.end <= m.index && /^,? ?(?:on|at|\(|)$/.test(tidy(raw.substring(last.end, m.index)))) last.parts.push(tidy(m[0]));
				else { last = {ch: ch, at: p[6], p: p, from: m.index, parts: [tidy(m[0])]}; typed.push(last); }
				last.end = end;
				last.says = tidy(raw.substring(last.from, end));
				last.text = "..." + tidy(raw.substring(Math.max(0, last.from - 24), end + 16)) + "...";
			}
		}
	}
)KJS"
R"KJS(	// (Whether what one names is there at all is asked of a whole book: a document may be a chapter of one that is not open.)
	var sections = null, depths = {};
	function isThere(says) {
		var plain = digits(says), n = /[0-9]+(?:[.\-][0-9]+)*/.exec(plain), word = plain.replace(/[0-9.\- ]+$/, "").toLowerCase();
		if (!n) return true;
		if (/^p(ages?|p?)$/.test(word) || new RegExp(PAGE_JA + "$").test(plain)) {
			for (var x = 0; x < prefixes.length; x++) if (pageOf[prefixes[x] + n[0].split("-")[0]] !== undefined) return true;
			return false;
		}
		if (/^(fig|figures?|tables?)$/.test(word) || words[word]) { var w = words[word] || words[word + "."]; if (/[.\-]/.test(n[0])) return true; return !groups[w] || captions[w + parseInt(n[0], 10)] === true; }
		if (!/^sections?$/.test(word)) return true;
		if (!sections) {
			sections = {};
			function there(s) { sections[s] = true; depths[s.split(/[.\-]/).length] = true; }
			for (var c = 0; c < chapters.length; c++) {
				var ch = chapters[c];
				for (var sid in ch.kinds) {
					var ps = ch.doc.stories.itemByID(parseInt(sid, 10)).paragraphs;
					if (!ps.length || ch.kinds[sid] == "TOC_STORY" || ch.kinds[sid] == "INDEXING_STORY") continue;
					var rs = ps.everyItem().bulletsAndNumberingResultText;
					if (!(rs instanceof Array)) rs = [rs];
					for (var i = 0; i < rs.length; i++) { var r = /[0-9]+(?:[.\-][0-9]+)*/.exec(tidy(rs[i])); if (r) there(r[0]); }
				}
				for (var k = 0; k < ch.paras.length; k++) { var r = /^[0-9]+(?:[.\-][0-9]+)*(?=[ .])/.exec(tidy(ch.paras[k][7])); if (r && !made(ch, ch.paras[k])) there(r[0]); }
			}
		}
		return !depths[n[0].split(/[.\-]/).length] || sections[n[0]] === true;
	}
	// What the page a reference names is headed, its largest words: whether it still leads there is seen at once. "" for no page, or none of these chapters'.
	var heads = {};
	function headOf(parts) {
		for (var k = 0; k < parts.length; k++) {
			var plain = digits(parts[k]), n = /[0-9]+/.exec(plain), name = null;
			if (!n || !(/^pp?(ages?|\.)/i.test(plain) || new RegExp(PAGE_JA + "$").test(plain))) continue;
			for (var x = 0; x < prefixes.length && name === null; x++) if (pageOf[prefixes[x] + n[0]] !== undefined) name = prefixes[x] + n[0];
			if (name === null) return "";
			if (heads[name] === undefined) {
				heads[name] = "";
				for (var c = 0; c < chapters.length; c++) if (chapters[c].name == pageOf[name]) {
					var top = query(chapters[c].doc, "select p.contents, max(r.size) from paragraphs p join runs r on r.story = p.story and r.part = p.part and r.part_id = p.part_id and r.start >= p.start"
						+ " and r.start < p.start + p.length where p.page = '" + name.replace(/'/g, "''") + "' and trim(p.contents, char(32,13,10,9,12288,65279,65532)) <> '' group by p.story, p.part, p.part_id, p.n order by 2 desc, p.start");
					if (top.length) heads[name] = "p." + name + " is headed \"" + tidy(top[0][0]).substr(0, 40) + "\"";
				}
			}
			return heads[name];
		}
		return "";
	}
	for (var i = 0; i < typed.length; i++) {
		var gone = [];
		for (var k = 0; isBook && k < typed[i].parts.length; k++) if (!isThere(typed[i].parts[k])) gone.push(typed[i].parts[k]);
		say(gone.length ? "typed to nothing" : "typed", typed[i].ch, typed[i].at, (gone.length ? "the book has no " + gone.join(", no ") + ": " : "typed by hand: ") + typed[i].text, typed[i].says, gone.length ? "" : headOf(typed[i].parts));
	}
}

)KJS"
R"KJS(function mine(r) { return r[0] == "reference" || r[0] == "reference wording" || r[0] == "contents" || r[0] == "index"; }
function same(r) { return [r[0], r[1], r[3], r[4], r[5]].join("\t"); }
// The rows an update is to end, as one text: the same after a round, and the next would change nothing.
function toDo() { var out = []; for (var i = 0; i < rows.length; i++) if (mine(rows[i])) out.push(same(rows[i])); return out.join("\n"); }

// Lines of a contents whose words were changed by hand, kept through its being made again: their words, not their page.
if (!(KEEP instanceof Array)) KEEP = KEEP ? [KEEP] : [];
var kept = [], NUMBER = /^[0-9]+(?:[.\-][0-9]+)*[.)]?\s+/;
function wordsOf(raw, how) {
	raw = raw.replace(/[\r\n]+$/, "");
	if (!how || how.page == "NONE") return raw;
	return how.page == "BEFORE_ENTRY" ? raw.replace(/^\s*\S+\s+/, "") : raw.replace(/\s+\S*$/, "");
}
function toKeep() {
	for (var i = 0; i < KEEP.length; i++) {
		var asked = tidy(KEEP[i]), one = null;
		for (var k = 0; k < worded.length && !one; k++) if (asked != "" && worded[k].words.indexOf(asked) == 0) one = worded[k];
		if (!one) throw new Error("no line of the contents that the text says otherwise begins \"" + clip(asked) + "\" (kesCheckReferences gives each as now) - nothing was made again");
		kept.push(one);
	}
}
function keptRow(r) { for (var i = 0; i < kept.length; i++) if (r[0] == "contents" && r[1] == kept[i].ch.name && r[4] == kept[i].words) return true; return false; }
function putBack(one) {
	var ps = one.ch.doc.stories.itemByID(parseInt(one.sid, 10));
	if (!ps.isValid) { var again = one.style.kesStories; ps = again.length ? again[0] : null; }
	ps = ps ? each(ps.paragraphs) : [];
	for (var i = 0; i < ps.length; i++) {
		var raw = String(ps[i].contents), now = wordsOf(raw, one.how), bare = tidy(now).replace(NUMBER, "");
		if (bare == "" || bare != one.says.replace(NUMBER, "")) continue;
		var mine = wordsOf(one.raw, one.how).replace(NUMBER, ""), from = (NUMBER.exec(now) || [""])[0].length, at = raw.indexOf(now) + from, a = 0, z = 0;
		now = now.substr(from);
		// (Only what differs, so that the rest keeps its look.)
		while (a < now.length && a < mine.length && now.charAt(a) == mine.charAt(a)) a++;
		while (z < now.length - a && z < mine.length - a && now.charAt(now.length - 1 - z) == mine.charAt(mine.length - 1 - z)) z++;
		if (now.length - z > a) ps[i].characters.itemByRange(at + a, at + now.length - z - 1).contents = mine.substring(a, mine.length - z);
		else ps[i].insertionPoints[at + a].contents = mine.substring(a, mine.length - z);
		return tidy(String(ps[i].contents));
	}
	return null;
}

// Every row as texts.
function texts(list) {
	for (var i = 0; i < list.length; i++) for (var k = 0; k < list[i].length; k++) list[i][k] = list[i][k] == null ? "" : String(list[i][k]);
	return list;
}

var opened = [], shut = [], levelWas = app.scriptPreferences.userInteractionLevel, front = null, windowed = null;
try {
	app.scriptPreferences.userInteractionLevel = UserInteractionLevels.NEVER_INTERACT;
	// (InDesign numbers a book by the one in front - KESDomRequest.cpp, BookInFront.)
	if (UPDATE && isBook && app.activeBook.fullName.fsName != HOLDER.fullName.fsName) {
		front = app.books.itemByName(app.activeBook.name);
		app.activeBook = HOLDER;
	}
	var chapters = chaptersOf(!UPDATE, opened, shut);
	if (shut.length) throw new Error("open these chapters first, so that what is changed in them can be undone - or, in run_python, indesign.each_chapter(book, None, save=True, references=True) opens, saves and closes them. Nothing was changed: " + shut.join(", "));
	if (!UPDATE) { read(chapters); return texts(rows.concat(notes)); }

	// ---- made to agree: the numbers, then the references, the contents and the index, till nothing changes any more (contents
	//      that grew by a page move every page after them)
	var first = null, failed = {}, out = [], was = null;
	for (var round = 0; round < 4; round++) {
		if (isBook) {
			if (HOLDER.automaticPagination) HOLDER.repaginate();
			HOLDER.updateChapterAndParagraphNumbers();
		}
		for (var c = 0; c < chapters.length; c++) chapters[c].doc.recompose();
		read(chapters);
		if (!first) { first = rows; toKeep(); }
		if (!stale.refs.length && !stale.toc.length && !stale.index.length) break;
		if (round == 3 || toDo() === was) break;
		was = toDo();
		for (var i = 0; i < stale.refs.length; i++) try { stale.refs[i].update(); } catch (e) { failed["a cross-reference: " + e.message] = true; }
		for (var i = 0; i < stale.toc.length; i++) try { stale.toc[i][0].updateTOC(stale.toc[i][1]); } catch (e) { failed["contents \"" + stale.toc[i][1].name + "\": " + e.message] = true; }
		for (var i = 0; i < stale.index.length; i++) {
			// (Made with no window open at all, an index that does not fit its frame ends InDesign - KESDomRequest.cpp, EndsInDesign.)
			if (!app.layoutWindows.length) windowed = app.documents.add();
			var how = stale.index[i].indexGenerationOptions, replaced = how.replaceExistingIndex;
			try { how.replaceExistingIndex = true; stale.index[i].indexes[0].generate(); } catch (e) { failed["the index of " + stale.index[i].name + ": " + e.message] = true; }
			how.replaceExistingIndex = replaced;
		}
	}
	for (var i = 0; i < kept.length; i++) {
		var now = putBack(kept[i]);
		out.push([now === null ? "failed" : "kept", "contents", kept[i].ch.name, "", now === null ? "the line was not found to give it its words back" : "its words as typed by hand", kept[i].words, now === null ? "" : now]);
	}
	var left = {};
	for (var i = 0; i < rows.length; i++) left[same(rows[i])] = (left[same(rows[i])] || 0) + 1;
	for (var i = 0; i < first.length; i++) if (mine(first[i])) { if (keptRow(first[i])) continue; if (left[same(first[i])]) left[same(first[i])]--; else out.push(["updated"].concat(first[i])); }
	for (var i = 0; i < rows.length; i++) if (rows[i][0] != "typed") out.push(["left"].concat(rows[i]));
	for (var f in failed) out.push(["failed", "", "", "", f, "", ""]);
	for (var c = 0; c < chapters.length; c++) for (var sid in chapters[c].kinds) {
		if (chapters[c].kinds[sid] != "TOC_STORY" && chapters[c].kinds[sid] != "INDEXING_STORY") continue;
		var s = chapters[c].doc.stories.itemByID(parseInt(sid, 10));
		if (s.isValid && s.overflows) out.push(["left", "overset", chapters[c].name, "", (chapters[c].kinds[sid] == "TOC_STORY" ? "the contents do not fit their" : "the index does not fit its") + " frames - indesign.flow(the last of them) lays more pages for it, and the numbers after it are due again", "", ""]);
	}
	for (var i = 0; i < notes.length; i++) out.push(["read"].concat(notes[i]));
	return texts(out);
} finally {
	if (windowed) windowed.close(SaveOptions.NO);
	if (front) app.activeBook = front;
	for (var i = opened.length - 1; i >= 0; i--) opened[i].close(SaveOptions.NO);
	app.scriptPreferences.userInteractionLevel = levelWas;
}
})(arguments[0], arguments[1], arguments[2])
)KJS";

ErrorCode Run(ScriptID methodID, IScriptRequestData* data, IScript* script, bool update, std::string& why)
{
	Utils<IExtendScriptUtils> utils;
	if (!utils.Exists())
	{
		why = "the ExtendScript utilities could not be reached";
		return kFailure;
	}
	ScriptListData given;
	given.push_back(ScriptData(script));
	given.push_back(ScriptData(static_cast<int16>(update ? 1 : 0), kTrue));
	ScriptData keep;
	if (update && data->ExtractRequestData(p_KESKeepLines, keep) == kSuccess && !keep.IsEmpty())
		given.push_back(keep);
	else
		given.push_back(ScriptData(static_cast<int16>(0), kTrue));
	ScriptRecordData arguments;
	arguments.push_back(ScriptIDValuePair(ScriptID(p_Arguments), ScriptData(given)));

	PMString text;
	text.SetTranslatable(kFalse);
	text.SetUTF8String(kScript);
	ScriptData job, result;
	job.SetPMString(text);
	// (An engine of its own: the caller's may be Python's or UXP's, and "main" is emptied at a script's end.)
	PMString engine("KohakuExtendScriptingReferences"), undoName("Update References"), errorString;
	engine.SetTranslatable(kFalse);
	undoName.SetTranslatable(kFalse);
	const ErrorCode ran = utils->RunScriptInEngine(engine, job, arguments, result, errorString, kFalse /*showErrorAlert*/,
												   kFalse /*invokeDebugger*/, RunScriptParams::kUndoEntireScript, undoName);
	if (ran != kSuccess || !errorString.IsEmpty())
	{
		errorString.SetTranslatable(kFalse);
		why = errorString.GetUTF8String().c_str();
		const std::string before = "Uncaught JavaScript exception: ";
		if (why.compare(0, before.size(), before) == 0)
			why.erase(0, before.size());
		if (why.empty())
			why = "error " + std::to_string(ran);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		return kFailure;
	}
	data->AppendReturnData(script, methodID, result);
	return kSuccess;
}

}	// anonymous namespace


ErrorCode KESCheckReferences::Check(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	return Run(methodID, data, script, false, why);
}

ErrorCode KESCheckReferences::Update(ScriptID methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	return Run(methodID, data, script, true, why);
}

// End, KESCheckReferences.cpp.
