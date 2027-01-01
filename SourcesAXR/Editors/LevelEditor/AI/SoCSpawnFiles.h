#pragma once
class IReader;
class CLevelSave;
struct xrGUID;
bool StageSoCGameGraph(IReader& Source, const xrGUID& SpawnGraph, const xr_string& Library, CLevelSave& Files);
bool CheckEmbeddedSpawn(IReader& File);

