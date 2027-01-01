// Roman-n/HybridXRay e9e52c53: xrRender/Private/PSLibrary.cpp and
// Editors/ParticleEditor/PSLibraryEditor.cpp. Data ownership stays in the SDK.
#include "ParticleActions.h"
#include "../LevelEditor/Scene/LevelSave.h"
#include <filesystem>

static bool ped_sort_pred(const PS::CPEDef* a, const PS::CPEDef* b)
{
    return xr_strcmp(a->Name(), b->Name()) < 0;
}

static bool pgd_sort_pred(const PS::CPGDef* a, const PS::CPGDef* b)
{
    return xr_strcmp(a->m_Name, b->m_Name) < 0;
}

void CPSLibrary::OnDestroy()
{
    for (PS::PEDIt e_it = m_PEDs.begin(); e_it != m_PEDs.end(); e_it++)
        xr_delete(*e_it);
    m_PEDs.clear();

    for (PS::PGDIt g_it = m_PGDs.begin(); g_it != m_PGDs.end(); g_it++)
        xr_delete(*g_it);
    m_PGDs.clear();
}
//----------------------------------------------------
PS::PEDIt CPSLibrary::FindPEDIt(LPCSTR Name)
{
    if (!Name)
        return m_PEDs.end();
    for (PS::PEDIt it = m_PEDs.begin(); it != m_PEDs.end(); it++)
        if (0 == xr_strcmp((*it)->Name(), Name))
            return it;
    return m_PEDs.end();

}

PS::CPEDef* CPSLibrary::FindPED(LPCSTR Name)
{
    PS::PEDIt it = FindPEDIt(Name);
    return (it == m_PEDs.end()) ? 0 : *it;
}

PS::PGDIt CPSLibrary::FindPGDIt(LPCSTR Name)
{
    if (!Name)
        return m_PGDs.end();
    for (PS::PGDIt it = m_PGDs.begin(); it != m_PGDs.end(); it++)
        if (0 == xr_strcmp((*it)->m_Name, Name))
            return it;
    return m_PGDs.end();

}

PS::CPGDef* CPSLibrary::FindPGD(LPCSTR Name)
{
    PS::PGDIt it = FindPGDIt(Name);
    return (it == m_PGDs.end()) ? 0 : *it;
}

void CPSLibrary::RenamePED(PS::CPEDef* src, LPCSTR new_name)
{
    R_ASSERT(src && new_name && new_name[0]);
    const shared_str OldName = src->m_Name;
    src->SetName(new_name);
    for (auto Group : m_PGDs)
    {
        for (auto Effect : Group->m_Effects)
        {
            for (auto Field : { &Effect->m_EffectName, &Effect->m_OnPlayChildName,
                &Effect->m_OnBirthChildName, &Effect->m_OnDeadChildName })
                if (*Field == OldName)
                    *Field = src->m_Name;
        }
    }
}

void CPSLibrary::RenamePGD(PS::CPGDef* src, LPCSTR new_name)
{
    R_ASSERT(src && new_name && new_name[0]);
    src->SetName(new_name);
}

void CPSLibrary::Remove(const char* nm)
{
    PS::PEDIt it = FindPEDIt(nm);
    if (it != m_PEDs.end())
    {
        xr_delete(*it);
        m_PEDs.erase(it);
    }
    else
    {
        PS::PGDIt it = FindPGDIt(nm);
        if (it != m_PGDs.end())
        {
            xr_delete(*it);
            m_PGDs.erase(it);
        }
    }
}

bool CPSLibrary::Load(const char* nm)
{
    // A just-written Save As path may not be in the VFS index yet.
    IReader* F = FS.r_open(nm);
    if (!F)
        return false;
    const bool Loaded = ReadLibrary(*F);
    FS.r_close(F);
    return Loaded;
}

bool CPSLibrary::ReadLibrary(IReader& Stream)
{
    IReader* F = &Stream;
    bool bRes = true;
    if (F->find_chunk(PS_CHUNK_VERSION) < sizeof(u16) || F->r_u16() != PS_VERSION)
        return false;
    // Only replace the shared library after both sections have been read.
    CPSLibrary Incoming;
    // second generation
    IReader* OBJ;
    OBJ = F->open_chunk(PS_CHUNK_SECONDGEN);
    if (OBJ)
    {
        IReader* O = OBJ->open_chunk(0);
        for (int count = 1; O; count++)
        {
            PS::CPEDef* def = xr_new<PS::CPEDef>();
            if (def->Load(*O))
                Incoming.m_PEDs.push_back(def);
            else
            {
                bRes = false;
                xr_delete(def);
            }
            O->close();
            if (!bRes)
                break;
            O = OBJ->open_chunk(count);
        }
        OBJ->close();
    }
    // second generation
    OBJ = F->open_chunk(PS_CHUNK_THIRDGEN);
    if (OBJ)
    {
        IReader* O = OBJ->open_chunk(0);
        for (int count = 1; O; count++)
        {
            PS::CPGDef* def = xr_new<PS::CPGDef>();
            if (def->Load(*O))
                Incoming.m_PGDs.push_back(def);
            else
            {
                bRes = false;
                xr_delete(def);
            }
            O->close();
            if (!bRes)
                break;
            O = OBJ->open_chunk(count);
        }
        OBJ->close();
    }

    // final
    if (!bRes)
    {
        Incoming.OnDestroy();
        return false;
    }
    OnDestroy();
    m_PEDs.swap(Incoming.m_PEDs);
    m_PGDs.swap(Incoming.m_PGDs);

    std::sort(m_PEDs.begin(), m_PEDs.end(), ped_sort_pred);
    std::sort(m_PGDs.begin(), m_PGDs.end(), pgd_sort_pred);

    return bRes;
}

using PS::CPGDef;

CPGDef const* const* CPSLibrary::particles_group_begin() const
{
    return (m_PGDs.size() ? &*m_PGDs.begin() : 0);
}

CPGDef const* const* CPSLibrary::particles_group_end() const
{
    return (m_PGDs.size() ? m_PGDs.data() + m_PGDs.size() : 0);
}

void CPSLibrary::particles_group_next(PS::CPGDef const* const*& iterator) const
{
    VERIFY(iterator);
    VERIFY(iterator >= particles_group_begin());
    VERIFY(iterator < particles_group_end());
    ++iterator;
}

shared_str const& CPSLibrary::particles_group_id(CPGDef const& particles_group) const
{
    return (particles_group.m_Name);
}

PS::CPEDef* CPSLibrary::AppendPED(PS::CPEDef* src)
{
    m_PEDs.push_back(xr_new<PS::CPEDef>());
    if (src)
    {
        CMemoryWriter Serialized;
        src->Save(Serialized);
        IReader Stream(Serialized.pointer(), Serialized.size());
        if (!m_PEDs.back()->Load(Stream))
        {
            xr_delete(m_PEDs.back());
            m_PEDs.pop_back();
            return nullptr;
        }
    }
    return m_PEDs.back();
}
//------------------------------------------------------------------------------

PS::CPGDef* CPSLibrary::AppendPGD(PS::CPGDef* src)
{
    m_PGDs.push_back(xr_new<PS::CPGDef>());
    if (src)
        m_PGDs.back()->Clone(src);
    return m_PGDs.back();
}


// Roman-n/HybridXRay PSLibrary::Load2 and ParticleEditor/PSLibraryEditor.cpp.
// The SDK has a project-local rawdata tree. Game archives are never write targets.
static bool ParticleFilePath(LPCSTR Path, LPCSTR Name, LPCSTR Extension, xr_string& Relative)
{
    if (!Name || !*Name || strpbrk(Name, ":/") || *Name == '\\' || strstr(Name, ".."))
        return false;
    Relative = xr_string(Name) + Extension;
    xr_strlwr(Relative);
    return xr_strlen(FS.get_path(Path)->m_Path) + Relative.size() < MAX_PATH;
}

bool CPSLibrary::Load2(LPCSTR Path)
{
    if (!FS.path_exist(Path))
        return false;
    FS_FileSet Files;
    if (!FS.file_list(Files, Path, FS_ListFiles, "*.pe,*.pg"))
        return false;
    CPSLibrary Incoming;
    for (const auto& File : Files)
    {
        xr_string Name = File.name.c_str();
        if (Name.size() < 4)
            continue;
        const xr_string Extension = Name.substr(Name.size() - 3);
        if (Extension != ".pe" && Extension != ".pg")
            continue;
        Name.resize(Name.size() - 3);
        xr_string Relative;
        if (!ParticleFilePath(Path, Name.c_str(), Extension.c_str(), Relative))
        {
            Incoming.OnDestroy();
            return false;
        }
        string_path Filename;
        FS.update_path(Filename, Path, Relative.c_str());
        CInifile Ini(Filename);
        bool Loaded;
        if (Extension == ".pe")
        {
            auto Effect = Incoming.AppendPED();
            Effect->SetName(Name.c_str());
            CParticleActions Actions;
            Loaded = Ini.line_exist("_effect", "flags") && Ini.line_exist("_effect", "max_particles") &&
                Effect->Load2(Ini) && Actions.Load2(Ini);
            if (Loaded)
                Actions.Compile(*Effect);
        }
        else
        {
            auto Group = Incoming.AppendPGD();
            Group->SetName(Name.c_str());
            Loaded = Ini.line_exist("_group", "flags") && Ini.line_exist("_group", "effects_count") && Group->Load2(Ini);
        }
        if (!Loaded)
        {
            Msg("! Cannot read particle definition: %s", Filename);
            Incoming.OnDestroy();
            return false;
        }
        Incoming.TextFiles.insert(Relative);
    }
    if (Incoming.TextFiles.empty())
        return false;
    OnDestroy();
    m_PEDs.swap(Incoming.m_PEDs);
    m_PGDs.swap(Incoming.m_PGDs);
    TextRoot = FS.get_path(Path)->m_Path;
    TextFiles.swap(Incoming.TextFiles);
    std::sort(m_PEDs.begin(), m_PEDs.end(), ped_sort_pred);
    std::sort(m_PGDs.begin(), m_PGDs.end(), pgd_sort_pred);
    return true;
}

bool CPSLibrary::Save2(LPCSTR Path)
{
    if (!FS.path_exist(Path))
        return false;
    const xr_string Root = FS.get_path(Path)->m_Path;
    CLevelSave Batch;
    xr_set<xr_string> Written;
    const auto Write = [&](auto Definition, LPCSTR Extension)
    {
        xr_string Relative;
        if (!ParticleFilePath(Path, *Definition->m_Name, Extension, Relative) || !Written.insert(Relative).second)
            return false;
        string_path Filename;
        FS.update_path(Filename, Path, Relative.c_str());
        CInifile Ini(static_cast<LPCSTR>(nullptr), FALSE, FALSE, FALSE);
        Definition->Save2(Ini);
        if constexpr (std::is_same_v<decltype(Definition), PS::CPEDef*>)
        {
            CParticleActions Actions;
            if (!Actions.Load(*Definition))
                return false;
            Actions.Save2(Ini);
        }
        std::error_code Error;
        std::filesystem::create_directories(std::filesystem::path(Filename).parent_path(), Error);
        if (Error)
            return false;
        Ini.save_as(Batch.Add(Filename));
        return true;
    };
    for (auto Effect : m_PEDs)
        if (!Write(Effect, ".pe"))
            return false;
    for (auto Group : m_PGDs)
        if (!Write(Group, ".pg"))
            return false;
    if (Written.empty() || !Batch.Commit())
        return false;

    // Only prune files known to this document, never unrelated project files.
    for (const auto& Relative : TextFiles)
    {
        if (TextRoot != Root || Written.count(Relative))
            continue;
        string_path Filename;
        FS.update_path(Filename, Path, Relative.c_str());
        if (!DeleteFileA(Filename) && GetLastError() != ERROR_FILE_NOT_FOUND)
        {
            Msg("! Cannot remove obsolete particle definition: %s", Filename);
            return false;
        }
    }
    TextRoot = Root;
    TextFiles.swap(Written);
    FS.rescan_path(FS.get_path(Path)->m_Path, TRUE);
    return true;
}

bool CPSLibrary::Save(const char* nm)
{
    CMemoryWriter F;
    WriteLibrary(F);
    return F.save_to(nm);
}

void CPSLibrary::WriteLibrary(IWriter& F)
{
    F.open_chunk(PS_CHUNK_VERSION);
    F.w_u16(PS_VERSION);
    F.close_chunk();

    F.open_chunk(PS_CHUNK_SECONDGEN);
    u32 chunk_id = 0;
    for (PS::PEDIt it = m_PEDs.begin(); it != m_PEDs.end(); ++it, ++chunk_id)
    {
        F.open_chunk(chunk_id);
        (*it)->Save(F);
        F.close_chunk();
    }
    F.close_chunk();

    F.open_chunk(PS_CHUNK_THIRDGEN);
    chunk_id = 0;
    for (PS::PGDIt g_it = m_PGDs.begin(); g_it != m_PGDs.end(); ++g_it, ++chunk_id)
    {
        F.open_chunk(chunk_id);
        (*g_it)->Save(F);
        F.close_chunk();
    }
    F.close_chunk();
}
