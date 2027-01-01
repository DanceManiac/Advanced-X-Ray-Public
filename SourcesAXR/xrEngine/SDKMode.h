#pragma once

#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

// Never match a directory name, -sdk_project or a separate play process as -sdk.
inline bool SDKArgument(LPCWSTR Name, char* Value = nullptr, int Capacity = 0)
{
	int Count = 0;
	LPWSTR* Args = CommandLineToArgvW(GetCommandLineW(), &Count);
	if (!Args)
		return false;
	bool Found = false;
	for (int Index = 1; Index < Count; ++Index)
	{
		if (_wcsicmp(Args[Index], Name) != 0)
			continue;
		Found = true;
		if (Value && (Index + 1 >= Count || Args[Index + 1][0] == L'-' ||
			!WideCharToMultiByte(CP_ACP, 0, Args[Index + 1], -1, Value, Capacity, nullptr, nullptr)))
			Value[0] = 0;
		break;
	}
	LocalFree(Args);
	return Found;
}

inline bool IsSDKMode()
{
	static const bool Active = SDKArgument(L"-sdk");
	return Active;
}
