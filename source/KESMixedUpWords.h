//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESMixedUpWords.h - what a person reads when InDesign has its plug-ins mixed up (KESMixedUp.h), in both languages.
//
//  Nothing of this is ever sent to a client: the check of the strings a client gets leaves the file out. UTF-8 with BOM: the Japanese
//  is read as written.
//
//========================================================================================

#ifndef __KESMixedUpWords_h__
#define __KESMixedUpWords_h__

#include <string>

namespace KESMixedUpWords
{
	/** The whole text. starting: InDesign has not come up yet, and the box asks whether to close it. file: the one a person has to delete. */
	inline std::wstring All(bool japanese, bool starting, const std::wstring& file)
	{
		if (japanese)
			return
				L"InDesign がプラグインを取り違えています（あるプラグインを、別のプラグインとして動かしています）。"
				L"プラグインのフォルダーを移動したり、名前を変えたりした後に起きます。"
				L"ファイルは壊れていませんが、このままでは InDesign が落ちたり、プラグインが動かなかったりします。\n\n" + (starting
				? L"直すには、InDesign を閉じた後で次のファイルを削除してください。次の起動で InDesign が作り直します（設定は残ります）。\n\n" + file
					+ L"\n\n今すぐ InDesign を閉じて、このファイルをエクスプローラーで表示しますか？ まだ何も開いていません。"
					  L"削除したら、InDesign をもう一度起動してください。"
				: L"直すには、作業を保存して InDesign を終了し、次のファイルを削除してから、もう一度起動してください。"
				  L"ファイルは InDesign が作り直します（設定は残ります）。\n\n" + file
					+ L"\n\nこのファイルを、今エクスプローラーで表示しますか？");
		return
			L"InDesign has its plug-ins mixed up: it is running one as if it were another. This happens after the folder of a plug-in was "
			L"moved or renamed. No file is damaged, but like this InDesign can crash, and plug-ins may not work.\n\n" + (starting
			? L"To put it right, delete this file once InDesign is closed. InDesign makes it again when it starts; your settings stay.\n\n" + file
				+ L"\n\nClose InDesign now and show the file in Explorer? Nothing is open yet. Delete the file, then start InDesign again."
			: L"To put it right, save your work, quit InDesign, delete this file and start InDesign again. InDesign makes the file anew; your "
			  L"settings stay.\n\n" + file
				+ L"\n\nShow the file in Explorer now?");
	}
}

#endif // __KESMixedUpWords_h__

// End, KESMixedUpWords.h.
