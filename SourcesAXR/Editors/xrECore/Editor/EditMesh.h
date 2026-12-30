// Roman-n/HybridXRay e9e52c53, EditMesh.h and EditObject.h.
#pragma once
#include "../Engine/EditorMotion.h"

#include <memory>

class CFrustum;
class CEditableObject;
class CEditorRenderDevice;
struct st_RenderVertex
{
    Fvector Position;
    Fvector2 UV;
    u32 Color;
    Fvector Normal;
};
static_assert(sizeof(st_RenderVertex) == 36);
struct st_SVert;
struct SRayPickInfo;
class SPickQuery;

struct CSurface
{
    enum { sf2Sided = 1 << 0 };
    shared_str Name, Shader, ShaderXRLC, GameMtl, Texture, VMap;
    Flags32 Flags;
    u32 FVF;
    u32 Channels;
};

const u8         vmtUV     = 0;
const u8         vmtWeight = 1;
struct st_VMapPt
{
    int vmap_index;
    int index;
    st_VMapPt()
    {
        vmap_index = -1;
        index      = -1;
    }
};
// uv's
class st_VMap
{
    FloatVec vm;

public:
    shared_str name;   // vertex uv map name
    struct
    {
        u8 type    :2;
        u8 polymap :1;
        u8 dim     :2;
        u8 reserved:3;
    };
    IntVec vindices;
    IntVec pindices;

public:
    st_VMap(LPCSTR nm = 0, u8 t = vmtUV, bool pm = false)
    {
        type    = t;
        polymap = pm;
        name    = nm;
        if (t == vmtUV)
            dim = 2;
        else
            dim = 1;
    }
    IC const Fvector2& getUV(int idx) const
    {
        VERIFY(type == vmtUV);
        return (Fvector2&)vm[idx * dim];
    }
    IC Fvector2& getUV(int idx)
    {
        VERIFY(type == vmtUV);
        return (Fvector2&)vm[idx * dim];
    }
    IC const float& getW(int idx) const
    {
        VERIFY(type == vmtWeight);
        return vm[idx];
    }
    IC const FloatVec& getVM() const
    {
        return vm;
    }
    IC float* getVMdata()
    {
        return vm.data();
    }
    IC float* getVMdata(int start)
    {
        return &*(vm.begin() + start * dim);
    }
    IC int VMdatasize()
    {
        return vm.size() * sizeof(float);
    }
    IC int* getVIdata()
    {
        return vindices.data();
    }
    IC int VIdatasize()
    {
        return vindices.size() * sizeof(int);
    }
    IC int* getPIdata()
    {
        return pindices.data();
    }
    IC int PIdatasize()
    {
        return pindices.size() * sizeof(int);
    }
    IC int size() const
    {
        return vm.size() / dim;
    }
    IC void resize(int cnt)
    {
        vm.resize(cnt * dim);
        vindices.resize(cnt);
        if (polymap)
            pindices.resize(cnt);
    }
    IC void appendUV(const float u, const float v)
    {
        vm.push_back(u);
        vm.push_back(v);
    }
    IC void appendUV(const Fvector2& uv)
    {
        appendUV(uv.x, uv.y);
    }
    IC void appendW(const float w)
    {
        vm.push_back(w);
    }
    IC void appendVI(const int vi)
    {
        vindices.push_back(vi);
    }
    IC void appendPI(const int pi)
    {
        VERIFY(polymap);
        pindices.push_back(pi);
    }
    IC void copyfrom(float* src, int cnt)
    {
        resize(cnt);
        CopyMemory(vm.data(), src, cnt * dim * 4);
    }
};
// faces
struct st_Face;
struct st_FaceVert
{
    typedef st_Face type_face;
    int             pindex;   // point index in PointList
    int             vmref;    // vm-ref index
    bool            gt(const st_FaceVert& v) const
    {
        return pindex > v.pindex;
    }
    bool eq(const st_FaceVert& v) const
    {
        return pindex == v.pindex;
    }
};
struct st_Face
{
    st_FaceVert pv[3];   // face vertices (P->P...)
    void        EdgeVerts(u8 e, st_FaceVert& v0, st_FaceVert& v1) const
    {
        VERIFY(e < 3);
        v0 = pv[e];
        v1 = pv[(e + 1) % 3];
    }
};

// mesh options
struct st_MeshOptions
{
    int m_Reserved0;
    int m_Reserved1;
    st_MeshOptions()
    {
        m_Reserved0 = 0;
        m_Reserved1 = 0;
    }
};

class CEditableMesh
{
    enum { flVisible = 1 << 0 };
    struct RenderBuffers;
    mutable std::shared_ptr<RenderBuffers> m_RenderBuffers;
    void FillRenderBuffer(const IntVec& Faces, const CSurface& Surface, const xr_vector<Fvector>& Normals, st_RenderVertex* Data) const;
    bool GenerateRenderBuffers(CEditorRenderDevice& Renderer, const CEditableObject& Parent, bool Animate) const;
    bool FillRenderBufferSkinned(const CEditableObject& Parent, const xr_vector<st_SVert>& Skin,
        const IntVec& Faces, const CSurface& Surface, st_RenderVertex* Data) const;
    struct CForm;
    std::shared_ptr<CForm> m_CFModel;
    void GenerateCFModel(const CEditableObject& Parent);
    xr_vector<Fvector> m_Vertices;
    xr_vector<u8> VertexTail;
    xr_vector<st_Face> m_Faces;
    Fbox m_Box;
    Flags8 m_Flags;
    st_MeshOptions m_Ops;
    xr_vector<u32> m_SmoothGroups;
    xr_vector<Fvector> m_Normals;
    xr_vector<xr_vector<st_VMapPt>> m_VMRefs;
    xr_map<xr_string, IntVec> m_SurfFaces;
    xr_vector<st_VMap> m_VMaps;
    u32 MapChunk = 0;
    xr_vector<u8> Extra;
public:
    shared_str m_Name;
    bool FrustumPick(const CFrustum& Frustum, const Fmatrix& Parent) const;
    bool Render(CEditorRenderDevice& Renderer, const Fmatrix& Transform, const CEditableObject& Parent,
        const xr_vector<CSurface>* Surfaces = nullptr, bool Animate = false) const;
    bool RayPick(float& Distance, const Fvector& Start, const Fvector& Direction,
        const Fmatrix& Inverse, CEditableObject& Parent, SRayPickInfo* Info);
    void RayQuery(const Fmatrix& World, const Fmatrix& Inverse, CEditableObject& Parent, SPickQuery& Query);
    void BoxQuery(const Fmatrix& World, const Fmatrix& Inverse, CEditableObject& Parent, SPickQuery& Query);
    void GenerateVNormals(const CEditableObject& Parent, xr_vector<Fvector>& Normals) const;
    bool GenerateSVertices(const CEditableObject& Parent, u32 Influence, xr_vector<st_SVert>& Vertices) const;
    void UnloadRenderBuffers() { m_RenderBuffers.reset(); }
    void UnloadCForm() { m_CFModel.reset(); }
    const auto& Vertices() const { return m_Vertices; }
    const auto& Faces() const { return m_Faces; }
    const auto& Normals() const { return m_Normals; }
    const auto& SmoothGroups() const { return m_SmoothGroups; }
    const auto& Maps() const { return m_VMaps; }
    const auto& References() const { return m_VMRefs; }
    const CSurface* GetSurfaceByFaceID(u32 Face, const CEditableObject& Parent) const;
    const auto& SurfaceFaces() const { return m_SurfFaces; }
    const Fbox& Box() const { return m_Box; }
    bool LoadMesh(IReader& F);
    void SaveMesh(IWriter& F);
    void Translate(const Fvector& Delta);
};
