// PickFile.cpp
//

#include <windows.h>
#include <shobjidl.h>
#include <stdlib.h>
#include <wchar.h>
#include "pickfile.h"

// Not in the original: the window of Windows where the player picks files, or folders. Several are possible. While it is
// open, the game goes on with the messages of its own window. Returns FALSE if nothing was picked.

BOOL PickFiles(HWND hWnd, BOOL bFolder, const WCHAR* pTitle, PICKUSE use)
{
	static const COMDLG_FILTERSPEC	filter[] = { { L"*.xch, *.zip", L"*.xch;*.zip" } };
	IFileOpenDialog*	pDialog = NULL;
	IShellItemArray*	pList = NULL;
	IShellItem*			pItem;
	WCHAR*				pName;
	WCHAR				folder[MAX_PATH];
	DWORD				options = 0, nb = 0, i, lg;
	HRESULT				hr;

	lg = GetCurrentDirectoryW(MAX_PATH, folder);
	hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog))))
	{
		pDialog->SetTitle(pTitle);
		pDialog->GetOptions(&options);
		options |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_ALLOWMULTISELECT | FOS_PATHMUSTEXIST;
		pDialog->SetOptions(options | (bFolder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
		if (!bFolder) pDialog->SetFileTypes(1, filter);
		if (SUCCEEDED(pDialog->Show(hWnd)) && SUCCEEDED(pDialog->GetResults(&pList)))
		{
			pList->GetCount(&nb);
			for (i = 0; i < nb; i++)
			{
				if (FAILED(pList->GetItemAt(i, &pItem))) continue;
				if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pName)))
				{
					use(pName, bFolder);
					CoTaskMemFree(pName);
				}
				pItem->Release();
			}
			pList->Release();
		}
		pDialog->Release();
	}
	if (SUCCEEDED(hr)) CoUninitialize();
	if (lg != 0 && lg < MAX_PATH) SetCurrentDirectoryW(folder);		// something in this window can have changed it
	return nb > 0;
}
