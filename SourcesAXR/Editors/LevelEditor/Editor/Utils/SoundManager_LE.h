// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils/SoundManager_LE.h
#pragma once

class CLevelSoundManager
{
    bool bNeedRefreshEnvGeom = false;
    void RealRefreshEnvGeometry();

public:
    void OnFrame();
    void RefreshEnvLibrary();
    void RefreshEnvGeometry() { bNeedRefreshEnvGeom = true; }
    bool MakeEnvGeometry(CMemoryWriter& F, bool bErrMsg = false);
    bool Validate();
    void Clear();
};
