#pragma once
#include <string>

// EFS indexes separate masks from zero. Win32 starts at one, with a
// combined filter only when there are multiple masks.
static DWORD MakeFilter(std::string& Filter, std::string& Extension, LPCSTR Caption, LPCSTR Patterns, int Index)
{
	Filter.clear();
	Extension.clear();
	const std::string Masks = Patterns && *Patterns ? Patterns : "*.*";
	auto Append = [&](const std::string& Mask)
	{
		Filter += Caption && *Caption ? Caption : (Masks == "*.*" ? "All files" : "");
		Filter += "(" + Mask + ")";
		Filter += '\0';
		Filter += Mask;
		Filter += '\0';
	};
	Append(Masks);
	const bool Multiple = Masks.find(';') != std::string::npos;
	DWORD Selected = 1;
	int Item = 0;
	for (size_t Start = 0; Start < Masks.size();)
	{
		const size_t End = Masks.find(';', Start);
		const auto Mask = Masks.substr(Start, End - Start);
		if (!Mask.empty())
		{
			if (Multiple)
			{
				Append(Mask);
				if (Item == Index)
					Selected = Item + 2;
			}
			if (!Item || Item == Index)
			{
				Extension.clear();
				if (Mask.compare(0, 2, "*.") == 0 && Mask.find_first_of("*?", 2) == std::string::npos)
					Extension = Mask.substr(2);
			}
			++Item;
		}
		if (End == std::string::npos)
			break;
		Start = End + 1;
	}
	Filter += '\0';
	return Selected;
}

// Explorer returns either one full path or directory\0name\0...\0\0.
// EFS consumers expect a comma-separated list of full paths.
static bool ExpandFileSelection(char* Buffer, size_t Capacity, size_t FileOffset)
{
	if (!Buffer || FileOffset >= Capacity)
		return false;
	const auto First = static_cast<const char*>(memchr(Buffer, 0, Capacity));
	if (!First || First == Buffer)
		return false;
	const size_t Length = First - Buffer;
	if (FileOffset < Length)
		return true;
	if (FileOffset != Length + 1)
		return false;
	std::string Directory(Buffer, Length), Paths;
	if (Directory.back() != '\\')
		Directory += '\\';
	for (size_t Offset = FileOffset; Offset < Capacity;)
	{
		const auto Name = Buffer + Offset;
		const auto End = static_cast<const char*>(memchr(Name, 0, Capacity - Offset));
		if (!End)
			return false;
		if (End == Name)
		{
			if (Paths.empty())
				return false;
			memcpy(Buffer, Paths.c_str(), Paths.size() + 1);
			return true;
		}
		if (!Paths.empty())
			Paths += ',';
		if (Paths.size() + Directory.size() + size_t(End - Name) >= Capacity)
			return false;
		Paths += Directory;
		Paths.append(Name, size_t(End - Name));
		Offset += (End - Name) + 1;
	}
	return false;
}
