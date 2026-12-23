//========================================================================================
//
//  KESValidateFile.cpp - a file checked against InDesign's own IDML schema, without opening it (2026-12-23). See the header.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IScript.h"
#include "IScriptEngine.h"
#include "IScriptError.h"
#include "IScriptRequestData.h"
#include "IScriptRequestHandler.h"
#include "IScriptUtils.h"
#include "ErrorUtils.h"
#include "FileUtils.h"
#include "PMString.h"
#include "ScriptData.h"
#include "ScriptInfo.h"
#include "ScriptReturnData.h"
#include "Utils.h"
#include "WideString.h"

#include "KESID.h"
#include "KESRust.h"
#include "KESScriptFile.h"
#include "KESScriptingDefs.h"
#include "KESValidateFile.h"
#include "kid/kid_idml.h"

#include <windows.h>				// the folder the schema is written into

#include <vector>

namespace
{
/** This InDesign's schema, once it was read. Main thread only. */
KidIdmlSchema* gSchema = nullptr;

const uint16_t* Units(const std::wstring& path)
{
	return reinterpret_cast<const uint16_t*>(path.c_str());		// wchar_t is a UTF-16 code unit on Windows
}

std::wstring PathOf(const IDFile& file)
{
	const WideString wide(FileUtils::SysFileToPMString(file));
	int32 count = 0;
	const UTF16TextChar* const units = wide.GrabUTF16Buffer(&count);
	return (units != nil && count > 0) ? std::wstring(reinterpret_cast<const wchar_t*>(units), static_cast<size_t>(count)) : std::wstring();
}

/** A folder under %TEMP% for the schema's files, taken away with them. Nothing else is written into it, and only files that
	stand right in it are deleted. */
class SchemaFolder
{
public:
	SchemaFolder()
	{
		wchar_t temp[MAX_PATH + 1] = { 0 };
		const DWORD length = ::GetTempPathW(MAX_PATH + 1, temp);
		if (length == 0 || length > MAX_PATH)
			return;
		const std::wstring start = std::wstring(temp, length) + L"kes-schema-" + std::to_wstring(::GetCurrentProcessId()) + L"-";
		for (int n = 1; n <= 100 && fPath.empty(); ++n)
		{
			const std::wstring path = start + std::to_wstring(n);
			if (::CreateDirectoryW(path.c_str(), nullptr))		// (one that is there already is not taken)
				fPath = path;
		}
	}
	~SchemaFolder()
	{
		if (fPath.empty())
			return;
		WIN32_FIND_DATAW found;
		const HANDLE search = ::FindFirstFileW((fPath + L"\\*").c_str(), &found);
		if (search != INVALID_HANDLE_VALUE)
		{
			do
			{
				if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
					::DeleteFileW((fPath + L"\\" + found.cFileName).c_str());
			} while (::FindNextFileW(search, &found));
			::FindClose(search);
		}
		::RemoveDirectoryW(fPath.c_str());
	}
	const std::wstring& Path() const { return fPath; }

private:
	SchemaFolder(const SchemaFolder&);
	SchemaFolder& operator=(const SchemaFolder&);

	std::wstring fPath;
};

/** app.generateIDMLSchema(folder, false), asked in the calling script's context. The parameter beside packageFormat is the
	folder: looked up in InDesign's own description of the method, as the SDK's headers do not name its code. */
bool WriteSchema(const std::wstring& folder, IScriptRequestData* data, IScript* application, std::string& why)
{
	const EngineContext& context = data->GetRequestContext();
	Utils<IScriptUtils> utils;
	InterfacePtr<IScriptRequestHandler> requests(utils.Exists() ? utils->QueryScriptRequestHandler(context) : nil);
	InterfacePtr<IScriptEngine> engine(context.QueryScriptEngine());
	InterfacePtr<IScriptRequestData> request(engine != nil ? engine->CreateScriptRequestData() : nil);
	const ScriptInfo::ObjectScriptElement* const info = application != nil ? application->GetObjectInfo(context) : nil;
	const ScriptInfo::MethodProviderPacket* const method = info != nil ? info->FindMethod(ScriptID(e_GenerateINXSchema)) : nil;
	if (requests == nil || request == nil || method == nil || method->Element() == nil)
	{
		why = "app.generateIDMLSchema could not be asked for";
		return false;
	}

	ScriptData to, package;
	to.SetFile(FileUtils::PMStringToSysFile(PMString(reinterpret_cast<const UTF16TextChar*>(folder.c_str()), static_cast<int32>(folder.size()))));
	package.SetBoolean(kFalse);
	const ScriptInfo::MethodParamList parameters = method->Element()->GetParameters(info);
	for (const ScriptInfo::MethodParam& parameter : parameters)
	{
		const bool isPackage = parameter.GetScriptID() == ScriptID(p_PackageFormat);
		request->InsertRequestData(parameter.GetScriptID(), isPackage ? package : to);
	}

	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	ErrorCode said = requests->DoHandleMethod(application, ScriptID(e_GenerateINXSchema), request);
	PMString words;
	InterfacePtr<IScriptError> told(request, UseDefaultIID());
	if (said == kSuccess && told != nil && told->GetErrorCode() != kSuccess)
	{
		said = told->GetErrorCode();
		words = told->GetErrorString();
	}
	if (said == kSuccess && request->GetNumReturnData(application) > 0)
	{
		const ScriptReturnData returned = request->GetNthReturnData(application, 0);
		said = returned.GetErrorCode();
		words = returned.GetErrorString();
	}
	if (said == kSuccess)
		said = ErrorUtils::PMGetGlobalErrorCode();
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	if (said == kSuccess)
		return true;
	why = "app.generateIDMLSchema failed" + (words.IsEmpty() ? std::string() : ": " + std::string(words.GetUTF8String()))
		  + " (InDesign error " + std::to_string(said) + ")";
	return false;
}

/** The schema, asked for and read the first time. One that could not be read is not kept: the next check tries again. */
bool HaveSchema(IScriptRequestData* data, IScript* application, std::string& why)
{
	if (gSchema != nullptr)
		return true;
	const SchemaFolder folder;
	std::string reason;
	if (folder.Path().empty())
		reason = "no folder could be made for it in the temporary folder";
	else if (WriteSchema(folder.Path(), data, application, reason))
	{
		KidIdmlSchema* const schema = ::kid_idml_schema(Units(folder.Path()), folder.Path().size());
		const KESRust::Answer read(::kid_idml_schema_ok(schema));
		if (read.Ok())
		{
			gSchema = schema;
			return true;
		}
		reason = read.Why();
		::kid_idml_schema_free(schema);
	}
	why = "nothing was checked: InDesign's own schema could not be had - " + reason;
	return false;
}
}	// anonymous namespace


ErrorCode KESValidateFile::Validate(IScriptRequestData* data, IScript* script, std::string& why)
{
	IDFile file;
	bool harmlessToo = false;
	if (!KESScriptFile::Given(data, file, why) || !KESScriptFile::HarmlessToo(data, harmlessToo, why))
		return kInvalidParameterError;
	if (!HaveSchema(data, script, why))
		return kFailure;

	const std::wstring path = PathOf(file);
	KESRust::Answer answer(::kid_idml_check(gSchema, Units(path), path.size()));
	if (!answer.Ok())
	{
		why = answer.Why();
		return kFailure;
	}
	const size_t problems = static_cast<size_t>(answer.NextInt());
	const size_t all = problems + static_cast<size_t>(answer.NextInt());
	std::vector<std::string> lines;
	for (size_t i = 0; i < (harmlessToo ? all : problems); ++i)
		lines.push_back(answer.NextText());
	data->AppendReturnData(script, ScriptID(e_KESValidateFile), KESScriptFile::Lines(lines));
	return kSuccess;
}

void KESValidateFile::Shutdown()
{
	::kid_idml_schema_free(gSchema);
	gSchema = nullptr;
}

// End, KESValidateFile.cpp.
