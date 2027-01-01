// Roman-n/HybridXRay e9e52c53, EditMeshRender.cpp. Static instances share immutable
// buffers. Actor Editor streams the weighted pose without rebuilding the mesh.
#include "EditorRenderDevice.h"
#include "EditObject.h"

#include "ExportSkeleton.h"

struct CEditableMesh::RenderBuffers
{
    struct st_RenderBuffer
    {
        Microsoft::WRL::ComPtr<ID3D11Buffer> Buffer;
        UINT Count;
        size_t SurfaceIndex;
        xr_string SurfaceName;
    };
    xr_vector<st_RenderBuffer> Surfaces;
    xr_vector<st_SVert> Skin;
    xr_vector<st_RenderVertex> Posed;
    ID3D11Device* Owner;
};

void CEditableMesh::FillRenderBuffer(const IntVec& Faces, const CSurface& Surface, const xr_vector<Fvector>& Normals, st_RenderVertex* Data) const
{
    for (int Index : Faces)
    {
        const auto& Face = m_Faces[Index];
        for (int Corner = 0; Corner < 3; ++Corner)
        {
            const auto& Point = Face.pv[Corner];
            auto& Output = Data[Corner];
            Output.Position = m_Vertices[Point.pindex];
            Output.UV.set(0.f, 0.f);
            for (const auto& Ref : m_VMRefs[Point.vmref])
            {
                const st_VMap& Map = m_VMaps[Ref.vmap_index];
                if (Map.type == vmtUV)
                {
                    Output.UV = Map.getUV(Ref.index);
                    break;
                }
            }
            const auto& N = Normals[Index * 3 + Corner];
            const u32 Light = u32(80.f + 155.f * _min(1.f, _abs(N.y)));
            Output.Normal = N;
            Output.Color = color_rgba(Light, Light, Light, 255);
        }
        if (Surface.Flags.is(CSurface::sf2Sided))
        {
            Data[3] = Data[2];
            Data[4] = Data[1];
            Data[5] = Data[0];
            for (int Back = 3; Back < 6; ++Back)
                Data[Back].Normal.invert();
            Data += 3;
        }
        Data += 3;
    }
}

bool CEditableMesh::GenerateRenderBuffers(CEditorRenderDevice& Renderer, const CEditableObject& Parent, bool Animate) const
{
    xr_vector<Fvector> Normals;
    auto Next = std::make_shared<RenderBuffers>();
    if (Animate)
    {
        if (!GenerateSVertices(Parent, 4, Next->Skin))
            return false;
    }
    else
        GenerateVNormals(Parent, Normals);
    Next->Owner = Renderer.Device.Get();
    const auto& Surfaces = Parent.Surfaces();
    for (const auto& Entry : m_SurfFaces)
    {
        auto Surface = std::find_if(Surfaces.begin(), Surfaces.end(), [&](const CSurface& Item)
        {
            return !stricmp(*Item.Name, Entry.first.c_str());
        });
        if (Surface == Surfaces.end())
            return false;
        const UINT PerFace = Surface->Flags.is(CSurface::sf2Sided) ? 6 : 3;
        if (Entry.second.empty() || Entry.second.size() > UINT_MAX / sizeof(st_RenderVertex) / PerFace)
            return false;

        UINT Count = UINT(Entry.second.size()) * PerFace;
        xr_vector<st_RenderVertex> Vertices;
        if (!Animate)
        {
            Vertices.resize(Count);
            FillRenderBuffer(Entry.second, *Surface, Normals, Vertices.data());
        }
        D3D11_BUFFER_DESC Desc = {};
        Desc.ByteWidth = UINT(sizeof(st_RenderVertex)) * Count;
        Desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        Desc.Usage = Animate ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
        Desc.CPUAccessFlags = Animate ? D3D11_CPU_ACCESS_WRITE : 0;
        D3D11_SUBRESOURCE_DATA Data = { Vertices.data(), 0, 0 };
        RenderBuffers::st_RenderBuffer Batch;
        if (FAILED(Renderer.Device->CreateBuffer(&Desc, Animate ? nullptr : &Data, &Batch.Buffer)))
            return false;
        Batch.Count = Count;
        Batch.SurfaceName = Entry.first;
        Batch.SurfaceIndex = Surface - Surfaces.begin();
        Next->Surfaces.push_back(std::move(Batch));
    }
    m_RenderBuffers = std::move(Next);
    return true;
}

bool CEditableMesh::Render(CEditorRenderDevice& Renderer, const Fmatrix& Transform, const CEditableObject& Parent,
    const xr_vector<CSurface>* Surfaces, bool Animate) const
{
    if (Surfaces && Surfaces->size() != Parent.Surfaces().size())
        return false;
    if (!Renderer.Recording)
        return false;
    if (!m_Flags.is(flVisible))
        return true;
    Fbox Bounds;
    Bounds.xform(m_Box, Transform);
    u32 Mask = Renderer.Frustum.getMask();
    if (!Animate && Renderer.Frustum.testAABB(&Bounds.min.x, Mask) == fcvNone)
        return true;
    if ((!m_RenderBuffers || m_RenderBuffers->Owner != Renderer.Device.Get() || Animate != !m_RenderBuffers->Skin.empty()) &&
        !GenerateRenderBuffers(Renderer, Parent, Animate))
        return false;

    if (!Renderer.ApplyTransform(Transform, Bounds))
        return false;
    const UINT Stride = sizeof(st_RenderVertex), Offset = 0;
    bool Complete = true;
    for (const auto& Batch : m_RenderBuffers->Surfaces)
    {
        if (Renderer.UseTextures)
        {
            const auto& Surface = (Surfaces ? *Surfaces : Parent.Surfaces())[Batch.SurfaceIndex];
            ID3D11ShaderResourceView* View = Renderer.GetTexture(*Surface.Texture);
            if (!View)
            {
                ++Renderer.Missing;
                continue;
            }
            Renderer.Commands->PSSetShaderResources(0, 1, &View);
        }
        if (Animate)
        {
            auto& Posed = m_RenderBuffers->Posed;
            Posed.resize(Batch.Count);
            auto Faces = m_SurfFaces.find(Batch.SurfaceName);
            if (Faces == m_SurfFaces.end() || !FillRenderBufferSkinned(Parent, m_RenderBuffers->Skin, Faces->second,
                Parent.Surfaces()[Batch.SurfaceIndex], Posed.data()))
                return false;
            D3D11_MAPPED_SUBRESOURCE Mapped = {};
            if (FAILED(Renderer.Commands->Map(Batch.Buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &Mapped)))
                return false;
            CopyMemory(Mapped.pData, Posed.data(), Batch.Count * sizeof(st_RenderVertex));
            Renderer.Commands->Unmap(Batch.Buffer.Get(), 0);
        }
        Renderer.Commands->IASetVertexBuffers(0, 1, Batch.Buffer.GetAddressOf(), &Stride, &Offset);
        Renderer.Commands->Draw(Batch.Count, 0);
        ++Renderer.Draws;
    }
    return Complete;
}

bool CEditableObject::Render(CEditorRenderDevice& Renderer, const Fmatrix& Transform,
    const xr_vector<CSurface>* Surfaces, bool Animate) const
{
    bool Complete = true;
    for (const auto& Mesh : m_Meshes)
        if (!Mesh.Render(Renderer, Transform, *this, Surfaces, Animate && IsSkeleton()))
            Complete = false;
    return Complete;
}
