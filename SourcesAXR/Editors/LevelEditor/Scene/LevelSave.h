#pragma once
#include "../../../xrCore/xrCore.h"

// The editor can write a .level with many separate .part files. Secure access
// to all destinations before truncating any. Keep rollback data in RAM only.
class CLevelSave
{
    struct File
    {
        xr_string Name;
        CMemoryWriter Data;
        xr_vector<u8> Original;
        HANDLE Handle = INVALID_HANDLE_VALUE;
        bool Created = false;
        bool Touched = false;

        bool Acquire()
        {
            Handle = CreateFileA(Name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (Handle == INVALID_HANDLE_VALUE)
                return false;
            Created = GetLastError() != ERROR_ALREADY_EXISTS;
            BY_HANDLE_FILE_INFORMATION Info = {};
            if (!GetFileInformationByHandle(Handle, &Info) || Info.nFileSizeHigh ||
                Info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT || Info.nNumberOfLinks != 1)
                return false;
            if (Created || !Info.nFileSizeLow)
                return true;
            Original.resize(Info.nFileSizeLow);
            DWORD Read = 0;
            return ReadFile(Handle, Original.data(), Info.nFileSizeLow, &Read, nullptr) && Read == Info.nFileSizeLow;
        }

        bool Write(const void* Buffer, DWORD Length)
        {
            LARGE_INTEGER Start = {};
            DWORD Written = 0;
            Touched = true;
            return SetFilePointerEx(Handle, Start, nullptr, FILE_BEGIN) &&
                (!Length || (WriteFile(Handle, Buffer, Length, &Written, nullptr) && Written == Length)) &&
                SetEndOfFile(Handle) && FlushFileBuffers(Handle);
        }

        void Release(bool Commit)
        {
            if (Handle == INVALID_HANDLE_VALUE)
                return;
            if (!Commit && !Created && Touched && !Write(Original.data(), DWORD(Original.size())))
                Msg("! SDK: failed to restore %s (%lu)", Name.c_str(), GetLastError());
            CloseHandle(Handle);
            Handle = INVALID_HANDLE_VALUE;
            if (!Commit && Created && !DeleteFileA(Name.c_str()))
                Msg("! SDK: cannot remove incomplete %s (%lu)", Name.c_str(), GetLastError());
        }
        ~File() { Release(false); }
    };
    xr_deque<File> Files;

public:
    CMemoryWriter& Add(const xr_string& Name)
    {
        File& Part = Files.emplace_back();
        Part.Name = Name;
        return Part.Data;
    }

    bool Commit()
    {
        bool Valid = !Files.empty();
        for (auto& Part : Files)
        {
            if (!Part.Data.size() || !Part.Acquire())
            {
                Msg("! SDK: cannot open %s for saving (%lu)", Part.Name.c_str(), GetLastError());
                Valid = false;
                break;
            }
        }
        if (Valid)
            for (auto& Part : Files)
            {
                if (!Part.Write(Part.Data.pointer(), Part.Data.size()))
                {
                    Msg("! SDK: cannot save %s (%lu)", Part.Name.c_str(), GetLastError());
                    Valid = false;
                    break;
                }
            }
        for (auto& Part : Files)
            Part.Release(Valid);
        Files.clear();
        return Valid;
    }
};
