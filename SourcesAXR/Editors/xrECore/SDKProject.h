#pragma once

// Called after AXR initializes its file system and selects a game.
// Mounts the original editor project alongside the active game's VFS.
struct SDKSourceReport
{
    unsigned int Instances = 0;
    unsigned int References = 0;
    unsigned int Missing = 0;
    bool IsLtx = false;
};

class EScene;

class SDKProject
{
    friend class EScene;
    static bool ReadSources(const char* MapName, SDKSourceReport& Report,
        bool External, const char* (*Substitute)(const char*), EScene* Scene);
public:
    static bool Mount(const char* ProjectDirectory);
    static bool CheckLevelSources(const char* MapName, SDKSourceReport& Report,
        bool External = true, const char* (*Substitute)(const char*) = nullptr);
};
