// Adapted from Roman-n/HybridXRay e9e52c53, xrECore/Engine.
//---------------------------------------------------------------------------
#pragma once

#include "xrGameMaterialLibraryInterface.h"

class PropValue;
class ButtonValue;
class PropItem;
class ListItem;
struct SChooseItem;
using PropItemVec = xr_vector<PropItem*>;
using ChooseItemVec = xr_vector<SChooseItem>;
class xrGameMaterialLibraryInterface;
class SGameMtlEditor: public SDKMaterial
{
public:
    void FillProp(PropItemVec& items, ListItem* owner);
    SGameMtlEditor();
    virtual ~SGameMtlEditor();
    virtual void Save(IWriter& fs);
    IC int       GetID()
    {
        return ID;
    }
};

class SGameMtlPairEditor: public SDKMaterialPair
{
public:
    shared_str BreakingSounds;
    shared_str StepSounds;
    shared_str CollideSounds;
    shared_str CollideParticles;
    shared_str CollideMarks;
    bool       m_EditParent = false;
    bool       m_EditCommand = false;
    PropValue* propBreakingSounds = nullptr;
    PropValue* propStepSounds = nullptr;
    PropValue* propCollideSounds = nullptr;
    PropValue* propCollideParticles = nullptr;
    PropValue* propCollideMarks = nullptr;
    void       OnFlagChange(PropValue* sender);
    void       OnParentClick(ButtonValue* sender, bool& bModif, bool& bSafe);
    void       OnCommandClick(ButtonValue* sender, bool& bModif, bool& bSafe);
    void       FillChooseMtl(ChooseItemVec& items, void* param);
    void FillProp(PropItemVec& items);
    void OnDrawUI();
    SGameMtlPairEditor(xrGameMaterialLibraryInterface* owner);
    void CopyFrom(SGameMtlPairEditor* parent);
    void TransferFromParent(SGameMtlPairEditor* parent);
    SGameMtlPairEditor* GetLastParentValue(u32 Flag);
    virtual ~SGameMtlPairEditor();
    BOOL         SetParent(int parent);
    virtual void Load(IReader& fs);
    virtual void Save(IWriter& fs);
};

class xrGameMaterialLibraryEditors: public xrGameMaterialLibraryInterface
{
    int material_index = 0;
    int material_pair_index = 0;

    SDKMaterialVec     materials;
    SDKMaterialPairVec material_pairs;

public:
    xrGameMaterialLibraryEditors();
    ~xrGameMaterialLibraryEditors();
    xrGameMaterialLibraryEditors(const xrGameMaterialLibraryEditors&) = delete;
    xrGameMaterialLibraryEditors& operator=(const xrGameMaterialLibraryEditors&) = delete;
    virtual void Unload()
    {
        for (SDKMaterialIt m_it = materials.begin(); materials.end() != m_it; ++m_it)
            xr_delete(*m_it);
        materials.clear();
        for (SDKMaterialPairIt p_it = material_pairs.begin(); material_pairs.end() != p_it; ++p_it)
            xr_delete(*p_it);
        material_pairs.clear();
    }
    // material routine
    virtual SDKMaterialIt GetMaterialIt(LPCSTR name)
    {
        for (SDKMaterialIt it = materials.begin(); materials.end() != it; ++it)
            if (0 == strcmpi(*(*it)->m_Name, name))
                return it;
        return materials.end();
    }
    virtual SDKMaterialIt GetMaterialIt(shared_str& name)
    {
        for (SDKMaterialIt it = materials.begin(); materials.end() != it; ++it)
            if (name.equal((*it)->m_Name))
                return it;
        return materials.end();
    }
    virtual SDKMaterialIt GetMaterialItByID(int id)
    {
        for (SDKMaterialIt it = materials.begin(); materials.end() != it; ++it)
            if ((*it)->ID == id)
                return it;
        return materials.end();
    }
    virtual u32 GetMaterialID(LPCSTR name)
    {
        SDKMaterialIt it = GetMaterialIt(name);
        return (it == materials.end()) ? GAMEMTL_NONE_ID : (*it)->ID;
    }
    // editor
    SDKMaterial*         AppendMaterial(SDKMaterial* parent);
    void              RemoveMaterial(LPCSTR name);
    virtual SDKMaterial* GetMaterialByID(int ID)
    {
        SDKMaterialIt it = GetMaterialItByID(ID);
        return materials.end() != it ? *it : 0;
    }
    virtual SDKMaterial* GetMaterial(LPCSTR name)
    {
        SDKMaterialIt it = GetMaterialIt(name);
        return materials.end() != it ? *it : 0;
    }
    virtual u16 GetMaterialIdx(int ID)
    {
        SDKMaterialIt it = GetMaterialItByID(ID);
        VERIFY(materials.end() != it);
        return (u16)(it - materials.begin());
    }
    virtual u16 GetMaterialIdx(LPCSTR name)
    {
        SDKMaterialIt it = GetMaterialIt(name);
        VERIFY(materials.end() != it);
        return (u16)(it - materials.begin());
    }
    virtual SDKMaterial* GetMaterialByIdx(u16 idx)
    {
        VERIFY(idx < (u16)materials.size());
        return materials[idx];
    }

    virtual SDKMaterialIt FirstMaterial()
    {
        return materials.begin();
    }
    virtual SDKMaterialIt LastMaterial()
    {
        return materials.end();
    }
    virtual u32 CountMaterial()
    {
        return materials.size();
    }

    void                  CopyMtlPairs(SDKMaterial* from, SDKMaterial* to);
    BOOL                  UpdateMtlPairs(SDKMaterial* src);
    BOOL                  UpdateMtlPairs();
    LPCSTR                MtlPairToName(int mtl0, int mtl1);
    void                  NameToMtlPair(LPCSTR name, int& mtl0, int& mtl1);
    void                  MtlNameToMtlPair(LPCSTR name, int& mtl0, int& mtl1);
    SDKMaterialPair*         CreateMaterialPair(int m0, int m1, SDKMaterialPair* parent = 0);
    SDKMaterialPair*         AppendMaterialPair(int m0, int m1, SDKMaterialPair* parent = 0);
    void                  RemoveMaterialPair(LPCSTR name);
    void                  RemoveMaterialPair(SDKMaterialPairIt rem_it);
    void                  RemoveMaterialPair(int mtl);
    void                  RemoveMaterialPair(int mtl0, int mtl1);
    SDKMaterialPairIt         GetMaterialPairIt(int id);
    SGameMtlPairEditor*   GetMaterialPair(int id);
    SDKMaterialPairIt         GetMaterialPairIt(u16 mtl0, u16 mtl1);
    virtual SDKMaterialPair* GetMaterialPair(u16 mtl0, u16 mtl1);
    SGameMtlPairEditor*   GetMaterialPair(LPCSTR name);
    virtual SDKMaterialPairIt FirstMaterialPair()
    {
        return material_pairs.begin();
    }
    virtual SDKMaterialPairIt LastMaterialPair()
    {
        return material_pairs.end();
    }

    // IO routines
    virtual void Load();
    bool TryReload();
    bool ReadLibrary(IReader& Stream, bool AllowEmpty = false);
    void WriteLibrary(IWriter& Stream);
    virtual bool Save();
};
