//========================================================================================
//
//  KESIndexDom.cpp
//
//  See KESIndexDom.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESIndexDom.h"
#include "KESIndex.h"
#include "GUID.h"						// DECLARE_GUID - what KESScriptingDefs.h's CLSIDs need first
#include "KESID.h"
#include "KESScriptingDefs.h"		// p_KESQuerySql ...

// Interface includes:
#include "IDataBase.h"
#include "IDocument.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ITextModel.h"
#include "ITextScriptUtils.h"			// QueryTextObject - a stretch of a story as a Text

// General includes:
#include "PersistUtils.h"
#include "PMString.h"
#include "RangeData.h"
#include "RequestContext.h"
#include "ScriptData.h"
#include "ScriptingDefs.h"				// en_Nothing, c_Text
#include "Utils.h"

#include <climits>
#include <vector>

namespace
{
	const size_t kMaxRows = 20000;

	std::string U8(PMString s)
	{
		s.SetTranslatable(kFalse);
		return s.GetUTF8String();
	}

	PMString Words(const std::string& utf8)
	{
		PMString s;
		s.SetUTF8String(utf8);
		s.SetTranslatable(kFalse);
		return s;
	}

	ScriptData Out(const KESSqlite::Value& v)
	{
		ScriptData out;
		switch (v.fKind)
		{
			case KESSqlite::Value::kInt:
				if (v.fInt >= INT_MIN && v.fInt <= INT_MAX)
					out.SetInt32(static_cast<int32>(v.fInt));
				else
					out.SetPMReal(PMReal(static_cast<double>(v.fInt)));		// (a 64-bit integer handed back fails in ExtendScript)
				break;
			case KESSqlite::Value::kReal:
				out.SetPMReal(PMReal(v.fReal));
				break;
			case KESSqlite::Value::kText:
				out.SetPMString(Words(v.fText));
				break;
			default:
				out.SetEnumeration(ScriptID(en_Nothing));
				break;
		}
		return out;
	}

	/** A value a script gave for a "?". */
	bool In(const ScriptData& given, KESSqlite::Value& out)
	{
		switch (given.GetType())
		{
			case ScriptData::s_string:
			{
				PMString s;
				given.GetPMString(s);
				out = KESSqlite::Value::Text(U8(s));
				return true;
			}
			case ScriptData::s_boolean:
			{
				bool16 b = kFalse;
				given.GetBoolean(&b);
				out = KESSqlite::Value::Int(b ? 1 : 0);
				return true;
			}
			case ScriptData::s_shortint:
			{
				int16 n = 0;
				given.GetInt16(&n);
				out = KESSqlite::Value::Int(n);
				return true;
			}
			case ScriptData::s_longint:
			{
				int32 n = 0;
				given.GetInt32(&n);
				out = KESSqlite::Value::Int(n);
				return true;
			}
			case ScriptData::s_longlongint:
			{
				int64 n = 0;
				given.GetInt64(&n);
				out = KESSqlite::Value::Int(n);
				return true;
			}
			case ScriptData::s_double:
			{
				PMReal r(0.0);
				given.GetPMReal(&r);
				const double d = ::ToDouble(r);
				// (A whole number comes from ExtendScript as a real: kept a whole number, so it equals an id.)
				if (d == static_cast<double>(static_cast<long long>(d)) && d > -9.0e15 && d < 9.0e15)
					out = KESSqlite::Value::Int(static_cast<long long>(d));
				else
					out = KESSqlite::Value::Real(d);
				return true;
			}
			case ScriptData::s_empty:
				out = KESSqlite::Value::Null();
				return true;
			case ScriptData::s_enumeration:
			{
				ScriptID id;
				given.GetEnumeration(&id);
				if (id.Get() != en_Nothing)
					return false;
				out = KESSqlite::Value::Null();
				return true;
			}
			default:
				return false;
		}
	}

	bool TextOf(IScriptRequestData* data, const ScriptID& id, std::string& out)
	{
		ScriptData given;
		PMString s;
		if (data->ExtractRequestData(id, given) != kSuccess || given.GetPMString(s) != kSuccess)
			return false;
		out = U8(s);
		return true;
	}

}


ErrorCode KESIndexDom::Query(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IDocument> doc(::GetUIDRef(script), UseDefaultIID());
	if (doc == nil)
	{
		why = "kesQuery is a document's - app.activeDocument.kesQuery(\"select ...\")";
		return kFailure;
	}
	std::string sql;
	if (!TextOf(data, ScriptID(p_KESQuerySql), sql))
	{
		why = "give the statement - doc.kesQuery(\"select count(*) from items\"); the tables: doc.kesQuery(\"select * from meta.tables\")";
		return kFailure;
	}
	std::vector<KESSqlite::Value> parameters;
	ScriptData given;
	if (data->ExtractRequestData(ScriptID(p_KESQueryParameters), given) == kSuccess)
	{
		ScriptListData list;
		if (given.GetType() != ScriptData::s_list || given.GetList(list) != kSuccess)
		{
			list.clear();
			list.push_back(given);
		}
		for (size_t i = 0; i < list.size(); ++i)
		{
			KESSqlite::Value v;
			if (!In(list[i], v))
			{
				why = "parameter " + std::to_string(i + 1) + ": a number, a string, true or false, or NothingEnum.NOTHING (NULL)";
				return kFailure;
			}
			parameters.push_back(v);
		}
	}
	KESIndex::Answer answer;
	if (!KESIndex::Query(doc, sql, parameters, kMaxRows, false, answer, why))
		return kFailure;
	if (answer.fTotal > kMaxRows)
	{
		why = "the statement answers " + std::to_string(answer.fTotal) + " rows; at most " + std::to_string(kMaxRows)
			+ " come back to a script - LIMIT and OFFSET take them in parts, or count them in the statement";
		return kFailure;
	}
	ScriptListData rows;
	{
		ScriptListData header;
		for (size_t c = 0; c < answer.fColumns.size(); ++c)
		{
			ScriptData name;
			name.SetPMString(Words(answer.fColumns[c]));
			header.push_back(name);
		}
		ScriptData one;
		one.SetList(header);
		rows.push_back(one);
	}
	for (size_t r = 0; r < answer.fRows.size(); ++r)
	{
		ScriptListData row;
		for (size_t c = 0; c < answer.fRows[r].size(); ++c)
			row.push_back(Out(answer.fRows[r][c]));
		ScriptData one;
		one.SetList(row);
		rows.push_back(one);
	}
	ScriptData out;
	out.SetList(rows);
	data->AppendReturnData(script, methodID, out);
	return kSuccess;
}

ErrorCode KESIndexDom::IndexTable(const ScriptID& methodID, IScriptRequestData* data, IScript* script, std::string& why)
{
	InterfacePtr<IDocument> doc(::GetUIDRef(script), UseDefaultIID());
	if (doc == nil)
	{
		why = "kesIndexTable is a document's";
		return kFailure;
	}
	std::string table, objects;
	if (!TextOf(data, ScriptID(p_KESIndexTableName), table))
	{
		why = "give the table's name - doc.kesIndexTable(\"cells\", \"stories/tables/cells\", [\"id\", \"contents\", \"row=parentRow.index\"])";
		return kFailure;
	}
	TextOf(data, ScriptID(p_KESIndexObjects), objects);
	std::vector<std::string> columns;
	ScriptData given;
	if (data->ExtractRequestData(ScriptID(p_KESIndexColumns), given) == kSuccess)
	{
		ScriptListData list;
		if (given.GetType() != ScriptData::s_list || given.GetList(list) != kSuccess)
		{
			list.clear();
			list.push_back(given);
		}
		for (size_t i = 0; i < list.size(); ++i)
		{
			PMString s;
			if (list[i].GetPMString(s) != kSuccess)
			{
				why = "a column is a string - \"contents\" or \"row=parentRow.index\"";
				return kFailure;
			}
			if (!s.IsEmpty())
				columns.push_back(U8(s));
		}
	}
	if (!columns.empty() && objects.empty())
	{
		why = "give the table's objects - steps from the document, as \"stories/tables/cells\"";
		return kFailure;
	}
	std::vector<std::string> names;
	if (!KESIndex::Define(doc, table, objects, columns, names, why))
		return kFailure;
	ScriptListData list;
	for (size_t i = 0; i < names.size(); ++i)
	{
		ScriptData name;
		name.SetPMString(Words(names[i]));
		list.push_back(name);
	}
	ScriptData out;
	out.SetList(list);
	data->AppendReturnData(script, methodID, out);
	return kSuccess;
}


// End, KESIndexDom.cpp.
