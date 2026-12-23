//========================================================================================
//
//  KESIndexSchema.cpp
//
//  See KESIndexSchema.h. Nothing of the SDK: this file is also built outside InDesign (a test program).
//
//  THE READING IS IN RUST (2026-11-24): rust/kid-index, reached through rust/include/kid/kid_index.h - what a caller
//  writes for a table's objects and columns is read there, the default tables are made there and the SQL is worded
//  there. This file hands each question on and copies the answer out (KESRust.h). The C++ it replaced was held
//  against it answer by answer before it went (a test program).
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESIndexSchema.h"

#include "KESRust.h"
#include "kid/kid_index.h"

namespace
{
	/** A column out of an answer (kid_index.h says how one is laid out). */
	KESIndexSchema::Column ColumnOf(KESRust::Answer& answer)
	{
		KESIndexSchema::Column c;
		c.fName = answer.NextText();
		c.fPath = answer.NextText();
		c.fPosition = answer.NextFlag();
		const long long steps = answer.NextInt();
		for (long long s = 0; s < steps && answer.IntsLeft() >= 2; ++s)
		{
			KESIndexSchema::Step step;
			step.fName = answer.NextText();
			step.fHasIndex = answer.NextFlag();
			step.fIndex = answer.NextInt32();
			c.fSteps.push_back(step);
		}
		return c;
	}

	/** A table out of an answer. */
	KESIndexSchema::Table TableOf(KESRust::Answer& answer)
	{
		KESIndexSchema::Table t;
		t.fName = answer.NextText();
		t.fObjects = answer.NextText();
		t.fCustom = answer.NextFlag();
		const long long steps = answer.NextInt();
		const long long keys = answer.NextInt();
		const long long columns = answer.NextInt();
		for (long long i = 0; i < steps && answer.TextsLeft() > 0; ++i)
			t.fObjectSteps.push_back(answer.NextText());
		for (long long i = 0; i < keys && answer.TextsLeft() > 0; ++i)
			t.fKey.push_back(answer.NextText());
		for (long long i = 0; i < columns && answer.IntsLeft() >= 2; ++i)
			t.fColumns.push_back(ColumnOf(answer));
		return t;
	}
}


bool KESIndexSchema::ParseColumn(const std::string& text, Column& out, std::string& why)
{
	out = Column();
	KESRust::Answer answer(::kid_index_column(KESRust::Bytes(text), text.size()));
	if (!answer.Ok())
	{
		why = answer.Why();
		return false;
	}
	out = ColumnOf(answer);
	return true;
}

bool KESIndexSchema::ParseObjects(const std::string& text, std::vector<std::string>& steps, std::string& why)
{
	steps.clear();
	KESRust::Answer answer(::kid_index_objects(KESRust::Bytes(text), text.size()));
	if (!answer.Ok())
	{
		why = answer.Why();
		return false;
	}
	while (answer.TextsLeft() > 0)
		steps.push_back(answer.NextText());
	return true;
}

bool KESIndexSchema::IsTableName(const std::string& name, std::string& why)
{
	const KESRust::Answer answer(::kid_index_table_name(KESRust::Bytes(name), name.size()));
	if (!answer.Ok())
	{
		why = answer.Why();
		return false;
	}
	return true;
}

bool KESIndexSchema::MakeTable(const std::string& name, const std::string& objects, const std::vector<std::string>& columns, Table& out, std::string& why)
{
	out = Table();
	KESRust::Strings given;
	for (size_t i = 0; i < columns.size(); ++i)
		given.Add(columns[i]);
	KESRust::Answer answer(::kid_index_make_table(KESRust::Bytes(name), name.size(), KESRust::Bytes(objects), objects.size(), given.Spans(),
													 given.Count(), given.Pool(), given.PoolSize()));
	if (!answer.Ok())
	{
		why = answer.Why();
		return false;
	}
	out = TableOf(answer);
	return true;
}

const std::vector<KESIndexSchema::Table>& KESIndexSchema::Defaults()
{
	static std::vector<Table> tables;
	if (!tables.empty())
		return tables;
	KESRust::Answer answer(::kid_index_defaults());
	const long long count = answer.NextInt();
	for (long long i = 0; i < count && answer.IntsLeft() >= 4; ++i)
		tables.push_back(TableOf(answer));
	return tables;
}

std::vector<std::string> KESIndexSchema::ChangesSql(const Table& t)
{
	KESRust::Strings names;
	names.Add(t.fName);
	for (size_t i = 0; i < t.fKey.size(); ++i)
		names.Add(t.fKey[i]);
	for (size_t i = 0; i < t.fColumns.size(); ++i)
		names.Add(t.fColumns[i].fName);
	KESRust::Answer answer(::kid_index_changes_sql(names.Spans(), names.Count(), t.fKey.size(), names.Pool(), names.PoolSize()));
	std::vector<std::string> out;
	while (answer.TextsLeft() > 0)
		out.push_back(answer.NextText());
	return out;
}

std::string KESIndexSchema::KeepAsBeforeSql(const Table& t)
{
	const KESRust::Answer answer(::kid_index_keep_sql(KESRust::Bytes(t.fName), t.fName.size()));
	return answer.Text(0);
}

// End, KESIndexSchema.cpp.
