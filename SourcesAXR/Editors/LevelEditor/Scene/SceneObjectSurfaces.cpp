// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/StaticObject/SceneObjectIO.cpp
#include "../../xrECore/Editor/EditObject.h"
#include "Scene.h"
#include "../Editor/Utils/iniStreamImpl.h"

static constexpr u32 SCENEOBJ_CHUNK_VERSION = 0x0900;
static constexpr u32 SCENEOBJ_CHUNK_FLAGS = 0x0905;
static constexpr u32 SCENEOBJ_CHUNK_SURFACE = 0x0906;

static bool ReadField(SIniFileStream& Stream, shared_str& Value)
{
    string128 Key;
    xr_sprintf(Key, "%06u", Stream.counter + 1);
    if (!Stream.ini->line_exist(*Stream.sect, Key))
        return false;
    xr_string Text;
    Stream.r_string(Text);
    if (Text.size() > 253)
        return false;
    Value = Text.c_str();
    return true;
}

bool CSceneObjectData::LoadSurfaces(CInifile& Ini, LPCSTR SectionName)
{
    Flags = Ini.line_exist(SectionName, "flags") ? Ini.r_u32(SectionName, "flags") : 0;
    if (!(Flags & flUseSurface))
        return true;
    SIniFileStream Stream;
    Stream.ini = &Ini;
    Stream.sect = SectionName;
    Stream.move_begin();
    if (!Ini.line_exist(SectionName, "000001"))
        return false;
    u32 Count;
    Stream.r_u32(Count);
    if (Count > Ini.r_section(SectionName).Data.size() / 6)
        return false;
    Overrides.resize(Count);
    for (auto& Surface : Overrides)
        for (auto Field : { &Surface.Name, &Surface.Shader, &Surface.ShaderXRLC, &Surface.GameMtl, &Surface.Texture, &Surface.VMap })
            if (!ReadField(Stream, *Field))
                return false;
    return true;
}

void CSceneObjectData::SaveSurfaces(CInifile& Ini, LPCSTR SectionName) const
{
    Ini.w_u32(SectionName, "flags", Flags);
    if (!(Flags & flUseSurface))
        return;
    SIniFileStream Stream;
    Stream.ini = &Ini;
    Stream.sect = SectionName;
    Stream.move_begin();
    Stream.w_u32(u32(Overrides.size()));
    for (const auto& Surface : Overrides)
        for (auto Field : { &Surface.Name, &Surface.Shader, &Surface.ShaderXRLC, &Surface.GameMtl, &Surface.Texture, &Surface.VMap })
            Stream.w_stringZ(**Field);
}

bool CSceneObjectData::ReadSurfaceList(IReader& Stream)
{
    if (Stream.elapsed() < 4)
        return false;
    const u32 Count = Stream.r_u32();
    if (Count > u32(Stream.elapsed()) / 6)
        return false;
    Overrides.resize(Count);
    for (auto& Surface : Overrides)
    {
        for (auto Field : { &Surface.Name, &Surface.Shader, &Surface.ShaderXRLC, &Surface.GameMtl, &Surface.Texture, &Surface.VMap })
        {
            if (!memchr(Stream.pointer(), 0, _min(254, int(Stream.elapsed()))))
                return false;
            Stream.r_stringZ(*Field);
        }
    }
    return true;
}

void CSceneObjectData::WriteSurfaceList(IWriter& Stream) const
{
    Stream.w_u32(u32(Overrides.size()));
    for (const auto& Surface : Overrides)
        for (auto Field : { &Surface.Name, &Surface.Shader, &Surface.ShaderXRLC, &Surface.GameMtl, &Surface.Texture, &Surface.VMap })
            Stream.w_stringZ(**Field ? **Field : "");
}

bool CSceneObjectData::LoadSurfaces(IReader& Body)
{
    if (const u32 Size = Body.find_chunk(SCENEOBJ_CHUNK_FLAGS))
    {
        if (Size != sizeof(u32))
            return false;
        Flags = Body.r_u32();
    }
    if (!(Flags & flUseSurface))
        return true;
    IReader* Chunk = Body.open_chunk(SCENEOBJ_CHUNK_SURFACE);
    // The original SoC writer kept flUseSurface even when it omitted the optional list.
    if (!Chunk)
        return Body.find_chunk(SCENEOBJ_CHUNK_VERSION) == sizeof(u16) && Body.r_u16() <= 0x0011;
    const bool Valid = ReadSurfaceList(*Chunk) && Chunk->eof();
    Chunk->close();
    return Valid;
}

bool CSceneObjectData::ResolveSurfaces()
{
    if (!(Flags & flUseSurface))
        return Overrides.empty();
    if (!Model)
        return false;
    auto Surfaces = Model->Surfaces();
    for (const auto& Override : Overrides)
    {
        auto It = std::find_if(Surfaces.begin(), Surfaces.end(), [&](const CSurface& Surface)
        {
            return Surface.Name == Override.Name;
        });
        if (It == Surfaces.end())
            return false;
        It->Shader = Override.Shader;
        It->ShaderXRLC = Override.ShaderXRLC;
        It->GameMtl = Override.GameMtl;
        It->Texture = Override.Texture;
        It->VMap = Override.VMap;
    }
    Overrides.swap(Surfaces);
    return true;
}
