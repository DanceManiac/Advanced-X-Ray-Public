#pragma once
#include "../../xrECore/Editor/LibraryHistory.h"

// HybridXRay LevelEditor, CustomObject and ESceneObjectLayer. Keep the original
// layer as the template so editor metadata and unedited fields survive a save.
struct CCustomObjectData
{
    shared_str Name;
    Fvector Position, Rotation, Scale;
    bool LoadLTX(CInifile& Ini, LPCSTR Section);
    void SaveLTX(CInifile& Ini, LPCSTR Section) const;
};

// Preserve private records of groups and spawns as one indexed unit.
struct CNestedSectionObject : CCustomObjectData
{
    struct ObjectSection
    {
        xr_string Suffix;
        CInifile::Items Fields;
    };
    xr_vector<ObjectSection> Sections;

    void ReadSections(CInifile& Ini, LPCSTR Section)
    {
        // Keep class-specific records, including nested spawn packets and attachments.
        Sections.clear();
        const auto Length = xr_strlen(Section);
        for (auto Entry : Ini.sections())
        {
            LPCSTR Key = *Entry->Name;
            if (!strncmp(Key, Section, Length) && (!Key[Length] || Key[Length] == '_'))
                Sections.push_back({Key + Length, Entry->Data});
        }
    }

    void WriteSections(CInifile& Ini, LPCSTR Section) const
    {
        for (const auto& Source : Sections)
        {
            const xr_string Key = xr_string(Section) + Source.Suffix;
            Ini.w_u32(Key.c_str(), "clsid", 0);
            auto& Target = Ini.r_section(Key.c_str());
            Target.Data = Source.Fields;
            Target.Ordered_Data = Source.Fields;
        }
    }
};

// These tools own one LTX section per object. Hold the original fields by value
// so a deletion cannot move private properties onto the next object.
struct CSingleSectionObject : CCustomObjectData
{
    CInifile::Items Fields;
    CSingleSectionObject()
    {
        Position.set(0, 0, 0);
        Rotation.set(0, 0, 0);
        Scale.set(1, 1, 1);
    }
    bool ReadSection(CInifile& Ini, LPCSTR Section, u32 Class)
    {
        if (!CCustomObjectData::LoadLTX(Ini, Section) || Ini.r_u32(Section, "clsid") != Class)
            return false;
        Fields = Ini.r_section(Section).Data;
        return true;
    }
    void WriteSection(CInifile& Ini, LPCSTR Section, u32 Class, u32 Version) const
    {
        Ini.w_u32(Section, "clsid", Class);
        if (Fields.empty())
        {
            Ini.w_string(Section, "name", *Name);
            Ini.w_u32(Section, "co_flags", 0);
        }
        else
        {
            // AXR keeps both indices. remove_line removes from both.
            auto& Target = Ini.r_section(Section);
            Target.Data = Fields;
            Target.Ordered_Data = Fields;
        }
        Ini.w_u32(Section, "version", Version);
        CCustomObjectData::SaveLTX(Ini, Section);
    }
};

struct CLightData : CSingleSectionObject
{
    struct SFuzzyData
    {
        enum EShapeType
        {
            fstSphere,
            fstBox,
            fstForceU8 = u8(-1)
        };
        EShapeType m_ShapeType;
        float      m_SphereRadius;
        Fvector    m_BoxDimension;
        s16        m_PointCount;
        FvectorVec m_Positions;
        SFuzzyData()
        {
            m_ShapeType    = fstSphere;
            m_SphereRadius = 0.1f;
            m_BoxDimension.set(0.1f, 0.1f, 0.1f);
            m_PointCount = 1;
            m_Positions.resize(m_PointCount, Fvector().set(0, 0, 0));
        }
        void Generate(Fvector& p)
        {
            switch (m_ShapeType)
            {
                case fstSphere:
                    p.random_point(m_SphereRadius);
                    break;
                case fstBox:
                    p.random_point(m_BoxDimension);
                    break;
            }
        }
        void SaveStream(IWriter& F);
        void LoadStream(IReader& F);
        void SaveLTX(CInifile& ini, LPCSTR sect_name) const;
        void LoadLTX(CInifile& ini, LPCSTR sect_name);
    };
    SFuzzyData Fuzzy;
    Fcolor m_Color;
    float m_Brightness, m_Range, m_Attenuation0, m_Attenuation1, m_Attenuation2, m_Cone, m_VirtualSize;
    shared_str m_AnimRef, m_FalloffTex;
    u32 m_Type, m_LControl;
    Flags32 m_Flags;
    BOOL m_UseInD3D;
    bool LoadLTX(CInifile& Ini, LPCSTR Section);
    void SaveLTX(CInifile& Ini, LPCSTR Section) const;
};

struct CGlowData : CSingleSectionObject
{
    shared_str m_ShaderName, m_TexName;
    float m_fRadius;
    Flags32 m_Flags;
    bool LoadLTX(CInifile& Ini, LPCSTR Section);
    void SaveLTX(CInifile& Ini, LPCSTR Section) const;
};

template<class Object>
struct ESceneLayerSettings {};

template<>
struct ESceneLayerSettings<CLightData>
{
    Fvector2 SunDirection = {};
    u32 NextControl = 0;
    RTokenVec Controls;
};

template <typename Object>
class ESceneObjectLayer : public ESceneLayerSettings<Object>
{
    xr_vector<u8> Original;
    xr_vector<Object> Objects;
    u32 ToolFlags = 0;
    CLibraryHistory History;

    bool Read(IReader& Data, CInifile* Map)
    {
        if (!Data.length() || *static_cast<const char*>(Data.pointer()) != '[')
            return false;
        CInifile Ini(&Data);
        if (Map)
        {
            for (LPCSTR Part : { "guid_g0", "guid_g1" })
                if (!Map->line_exist("guid", Part) || !Ini.line_exist("guid", Part) ||
                    Map->r_u64("guid", Part) != Ini.r_u64("guid", Part))
                    return false;
        }
        if (!Ini.line_exist("main", "objects_count"))
            return false;
        const u32 Count = Ini.r_u32("main", "objects_count");
        if (Count > u32(Data.length()) / 16)
            return false;
        xr_vector<Object> Incoming;
        for (u32 Index = 0; Index < Count; ++Index)
        {
            string64 Section;
            xr_sprintf(Section, "object_%u", Index);
            if (!Incoming.emplace_back().LoadLTX(Ini, Section))
                return false;
        }
        if constexpr (std::is_same_v<Object, CGlowData>)
            ToolFlags = Ini.line_exist("main", "flags") ? Ini.r_u32("main", "flags") : 0;
        if constexpr (std::is_same_v<Object, CLightData>)
        {
            if (!Ini.section_exist("lcontrols") || !Ini.line_exist("main", "flags") ||
                !Ini.line_exist("main", "sun_shadow_dir") || !Ini.line_exist("main", "lcontrol_last_idx"))
                return false;
            ToolFlags = Ini.r_u32("main", "flags");
            this->SunDirection = Ini.r_fvector2("main", "sun_shadow_dir");
            this->NextControl = Ini.r_u32("main", "lcontrol_last_idx");
            this->Controls.clear();
            for (const auto& Control : Ini.r_section("lcontrols").Data)
                this->Controls.emplace_back(*Control.first, Ini.r_u32("lcontrols", *Control.first));
        }
        Objects.swap(Incoming);
        return true;
    }

    void Write(CMemoryWriter& Output) const
    {
        IReader Data(const_cast<u8*>(Original.data()), int(Original.size()));
        CInifile Ini(&Data);
        Ini.set_readonly(false);
        Ini.set_override_names(TRUE);
        if constexpr (std::is_base_of_v<CSingleSectionObject, Object> || std::is_base_of_v<CNestedSectionObject, Object>)
        {
            auto& Sections = Ini.sections();
            auto End = std::remove_if(Sections.begin(), Sections.end(), [](CInifile::Sect* Entry)
            {
                u32 Index;
                char Tail;
                const int Fields = sscanf(*Entry->Name, "object_%u%c", &Index, &Tail);
                if (Fields != 1 && !(std::is_base_of_v<CNestedSectionObject, Object> && Fields == 2 && Tail == '_'))
                    return false;
                xr_delete(Entry);
                return true;
            });
            Sections.erase(End, Sections.end());
        }
        if constexpr (std::is_same_v<Object, CGlowData>)
            Ini.w_u32("main", "flags", ToolFlags);
        if constexpr (std::is_same_v<Object, CLightData>)
        {
            Ini.w_u32("main", "flags", ToolFlags);
            Ini.w_fvector2("main", "sun_shadow_dir", this->SunDirection);
            Ini.w_u32("main", "lcontrol_last_idx", this->NextControl);
            auto& Controls = Ini.r_section("lcontrols");
            Controls.Data.clear();
            Controls.Ordered_Data.clear();
            for (const auto& Control : this->Controls)
                Ini.w_u32("lcontrols", *Control.name, Control.id);
        }
        Ini.w_u32("main", "objects_count", u32(Objects.size()));
        for (u32 Index = 0; Index < Objects.size(); ++Index)
        {
            string64 Section;
            xr_sprintf(Section, "object_%u", Index);
            Objects[Index].SaveLTX(Ini, Section);
        }
        Ini.save_as(Output);
    }

public:
    ESceneObjectLayer() = default;
    ESceneObjectLayer(const ESceneObjectLayer&) = delete;
    ESceneObjectLayer& operator=(const ESceneObjectLayer&) = delete;
    ESceneObjectLayer(ESceneObjectLayer&&) = default;
    ESceneObjectLayer& operator=(ESceneObjectLayer&&) = default;

    bool Load(LPCSTR Path, CInifile* Map = nullptr)
    {
        IReader* Source = FS.r_open(Path);
        if (!Source)
            return false;
        const bool Loaded = ReadDocument(*Source, Map);
        FS.r_close(Source);
        return Loaded;
    }

    bool ReadDocument(IReader& Source, CInifile* Map)
    {
        const auto Begin = static_cast<const u8*>(Source.pointer());
        if (!Read(Source, Map))
            return false;
        Original.assign(Begin, Begin + Source.length());
        History.Clear();
        Modified();
        History.MarkSaved();
        return true;
    }

    u32& Flags() { return ToolFlags; }

    bool Append(LPCSTR Name, Object&& Item)
    {
        static_assert(std::is_base_of_v<CSingleSectionObject, Object>);
        if (!Available() || !Name || !*Name || xr_strlen(Name) >= 128 || strpbrk(Name, " \t\r\n;=[]\"/"))
            return false;
        for (const auto& Other : Objects)
            if (!stricmp(*Other.Name, Name))
                return false;
        Item.Name = Name;
        Item.Fields.clear();
        Objects.push_back(std::move(Item));
        Modified();
        return true;
    }

    bool Remove(size_t Index)
    {
        static_assert(std::is_base_of_v<CSingleSectionObject, Object>);
        if (Index >= Objects.size())
            return false;
        Objects.erase(Objects.begin() + Index);
        Modified();
        return true;
    }

    bool Save(LPCSTR Path)
    {
        if (Original.empty() || !Path || !*Path)
            return false;
        CMemoryWriter Data;
        Write(Data);
        if (!Data.save_to(Path))
            return false;
        History.Push(Data, 64);
        History.MarkSaved();
        return true;
    }

    void Modified()
    {
        if (Original.empty())
            return;
        CMemoryWriter Data;
        Write(Data);
        History.Push(Data, 64);
    }

    bool StepHistory(bool Forward)
    {
        return History.Step(Forward, [this](IReader& Data) { return Read(Data, nullptr); });
    }

    void MarkSaved() { History.MarkSaved(); }
    u64 Revision() const { return History.Revision(); }
    bool RestoreRevision(u64 RevisionId)
    {
        return History.Seek(RevisionId, [this](IReader& Data) { return Read(Data, nullptr); });
    }
    bool IsModified() const { return History.Dirty(); }
    auto& Items() { return Objects; }
    const auto& Items() const { return Objects; }
    bool Available() const { return !Original.empty(); }
};

// SceneIO.cpp::LoadLevelPartLTX reads consecutive .part, .part1, ... files.
// Each fragment has its own template, history, and save destination.
template<typename Object>
class ESceneLevelParts : public ESceneObjectLayer<Object>
{
    using Document = ESceneObjectLayer<Object>;
    xr_deque<Document> OtherParts;
    u32 Active = 0;

public:
    bool Load(LPCSTR Path, CInifile* Map)
    {
        if (!Document::Load(Path, Map))
            return false;
        OtherParts.clear();
        Active = 0;
        for (u32 Index = 1; ; ++Index)
        {
            string32 Suffix;
            xr_sprintf(Suffix, "%u", Index);
            const auto Name = xr_string(Path) + Suffix;
            if (!FS.exist(Name.c_str()))
                break;
            if (!OtherParts.emplace_back().Load(Name.c_str(), Map))
                return false;
        }
        if (Document::Items().empty())
            for (u32 i = 0; i < OtherParts.size(); ++i)
                if (!OtherParts[i].Items().empty())
                {
                    SelectPart(i + 1);
                    break;
                }
        return true;
    }

    template<typename Predicate>
    bool Any(Predicate Test) const
    {
        const auto Matches = [&](const Document& Part)
        {
            return std::any_of(Part.Items().begin(), Part.Items().end(), Test);
        };
        return Matches(*this) || std::any_of(OtherParts.begin(), OtherParts.end(), Matches);
    }

    bool InitializePart(u32 Index, CMemoryWriter& Data)
    {
        if (Index > PartCount())
            return false;
        if (Index == PartCount())
            OtherParts.emplace_back();
        IReader Source(Data.pointer(), Data.size());
        return Part(Index).ReadDocument(Source, nullptr);
    }

    Document& Part(u32 Index)
    {
        VERIFY(Index < PartCount());
        return Index == Active ? static_cast<Document&>(*this) : OtherParts[Index ? Index - 1 : Active - 1];
    }

    void MarkSaved()
    {
        for (u32 Index = 0; Index < PartCount(); ++Index)
            Part(Index).MarkSaved();
    }

    void WriteRevisions(IWriter& Data)
    {
        Data.w_u32(PartCount());
        for (u32 Index = 0; Index < PartCount(); ++Index)
            Data.w_u64(Part(Index).Revision());
    }

    bool ReadRevisions(IReader& Data)
    {
        if (Data.r_u32() != PartCount())
            return false;
        xr_vector<u64> Previous;
        for (u32 Index = 0; Index < PartCount(); ++Index)
        {
            Previous.push_back(Part(Index).Revision());
            if (Part(Index).RestoreRevision(Data.r_u64()))
                continue;
            for (u32 Restore = 0; Restore < Index; ++Restore)
                Part(Restore).RestoreRevision(Previous[Restore]);
            return false;
        }
        return true;
    }

    u32 PartCount() const { return OtherParts.size() + 1; }
    u32 CurrentPart() const { return Active; }

    bool SelectPart(u32 Index)
    {
        if (Index >= PartCount())
            return false;
        if (Active != Index)
        {
            Document& Current = *this;
            if (Active)
                std::swap(Current, OtherParts[Active - 1]);
            if (Index)
                std::swap(Current, OtherParts[Index - 1]);
            Active = Index;
        }
        return true;
    }

    bool IsModified() const
    {
        if (Document::IsModified())
            return true;
        for (const auto& Part : OtherParts)
            if (Part.IsModified())
                return true;
        return false;
    }
};
