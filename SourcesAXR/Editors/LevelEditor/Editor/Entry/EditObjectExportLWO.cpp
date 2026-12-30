// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Entry/EditObjectExportLWO.cpp.
#include "../UI_LevelMain.h"
#include "../../../xrECore/Editor/EditObject.h"
#include "../Utils/FS2.h"

// HybridXRay EditMeshModify.cpp, CEditableMesh::RebuildVMaps.
// Old VMAPS store only face-corner references. Keep the editable mesh and
// its original serialized layout intact when rebuilding indices for LWO.
static bool RebuildVMaps(const CEditableMesh& Mesh, xr_vector<st_VMap>& Maps)
{
    xr_vector<xr_map<int, int>> Points(Mesh.Maps().size());
    for (const auto& Map : Mesh.Maps())
    {
        if ((Map.type == vmtUV && Map.dim != 2) || (Map.type == vmtWeight && Map.dim != 1) ||
            (Map.type != vmtUV && Map.type != vmtWeight))
            return false;
        Maps.emplace_back(*Map.name, Map.type);
        Maps.emplace_back(*Map.name, Map.type, true);
    }
    for (u32 Face = 0; Face < Mesh.Faces().size(); ++Face)
    {
        for (const auto& Corner : Mesh.Faces()[Face].pv)
        {
            for (const auto& Ref : Mesh.References()[Corner.vmref])
            {
                const auto& Src = Mesh.Maps()[Ref.vmap_index];
                auto First = Points[Ref.vmap_index].emplace(Corner.pindex, Ref.index);
                if (!First.second && (Src.type == vmtWeight ||
                    Src.getUV(First.first->second).similar(Src.getUV(Ref.index), 0.000001f)))
                    continue;
                auto& Dest = Maps[Ref.vmap_index * 2 + (First.second ? 0 : 1)];
                Dest.appendVI(Corner.pindex);
                if (Dest.polymap)
                    Dest.appendPI(Face);
                if (Src.type == vmtUV)
                    Dest.appendUV(Src.getUV(Ref.index));
                else
                    Dest.appendW(Src.getW(Ref.index));
            }
        }
    }
    return true;
}

bool CEditableObject::ExportLWO(LPCSTR fname)
{
    if (!fname || !*fname || m_Meshes.empty() || m_Meshes.size() > 65535 || m_Surfaces.size() > 65535)
        return false;

    CLWMemoryStream F;
    xr_vector<shared_str> Images;
    F.begin_save();
    F.open_chunk(ID_TAGS);
    for (const auto& S : m_Surfaces)
    {
        F.w_stringZ(*S.Name);
        if (std::find(Images.begin(), Images.end(), S.Texture) == Images.end())
            Images.push_back(S.Texture);
    }
    F.close_chunk();
    // LightWave reserves clip index zero for an unassigned image.
    for (u32 Index = 0; Index < Images.size(); ++Index)
    {
        F.open_chunk(ID_CLIP);
        F.w_u32(Index + 1);
        F.open_subchunk(ID_STIL);
        F.w_stringZ(*Images[Index] ? *Images[Index] : "");
        F.close_subchunk();
        F.close_chunk();
    }
    for (const auto& S : m_Surfaces)
    {
        const auto Image = std::find(Images.begin(), Images.end(), S.Texture);
        F.Wsurface(*S.Name, S.Flags.is(CSurface::sf2Sided), u16(Image - Images.begin() + 1),
            S.VMap.size() ? *S.VMap : "Texture", *S.Shader, *S.ShaderXRLC);
    }
    for (u32 Layer = 0; Layer < m_Meshes.size(); ++Layer)
    {
        const auto& Mesh = m_Meshes[Layer];
        if (Mesh.Vertices().size() > 0x1000000 || Mesh.Faces().size() > 0x1000000)
            return false;
        F.w_layer(u16(Layer), *Mesh.m_Name);
        F.open_chunk(ID_BBOX);
        F.w_vector(Mesh.Box().min);
        F.w_vector(Mesh.Box().max);
        F.close_chunk();
        F.open_chunk(ID_PNTS);
        for (const auto& Point : Mesh.Vertices())
            F.w_vector(Point);
        F.close_chunk();
        F.open_chunk(ID_POLS);
        F.w_u32(ID_FACE);
        for (const auto& Face : Mesh.Faces())
            F.w_face3(Face.pv[0].pindex, Face.pv[1].pindex, Face.pv[2].pindex);
        F.close_chunk();
        F.open_chunk(ID_PTAG);
        F.w_u32(ID_SURF);
        for (const auto& Group : Mesh.SurfaceFaces())
        {
            auto Surface = std::find_if(m_Surfaces.begin(), m_Surfaces.end(),
                [&](const CSurface& S) { return !stricmp(*S.Name, Group.first.c_str()); });
            if (Surface == m_Surfaces.end())
                return false;
            for (int Index : Group.second)
            {
                F.w_vx(Index);
                F.w_u16(u16(Surface - m_Surfaces.begin()));
            }
        }
        F.close_chunk();
        xr_vector<st_VMap> Rebuilt;
        const bool Legacy = std::any_of(Mesh.Maps().begin(), Mesh.Maps().end(),
            [](const st_VMap& Map) { return Map.size() && Map.vindices.empty(); });
        if (Legacy && !RebuildVMaps(Mesh, Rebuilt))
            return false;
        for (const auto& Map : Legacy ? Rebuilt : Mesh.Maps())
        {
            if (!Map.size())
                continue;
            if (!Map.name.size() || (Map.type == vmtUV ? Map.dim != 2 : Map.dim != 1))
                return false;
            F.begin_vmap(Map.polymap, Map.type == vmtUV ? ID_TXUV : ID_WGHT, Map.dim, *Map.name);
            for (int Index = 0; Index < Map.size(); ++Index)
            {
                if (u32(Map.vindices[Index]) >= Mesh.Vertices().size() ||
                    (Map.polymap && u32(Map.pindices[Index]) >= Mesh.Faces().size()))
                    return false;
                const float* Data = Map.getVM().data() + Index * Map.dim;
                if (Map.polymap)
                    F.w_vmad(Map.vindices[Index], Map.pindices[Index], Map.dim, Data);
                else
                    F.w_vmap(Map.vindices[Index], Map.dim, Data);
            }
            F.end_vmap();
        }
    }
    return F.end_save(fname);
}
