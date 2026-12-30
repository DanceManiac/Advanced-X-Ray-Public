#pragma once
#include "../../../xrCore/xrCore.h"

class CSDKSpawnBuild
{
    struct Data;
    std::unique_ptr<Data> Job;

public:
    CSDKSpawnBuild();
    ~CSDKSpawnBuild();
    bool Start(LPCSTR Level, LPCSTR Name, bool SoC);
    DWORD Step();
};
