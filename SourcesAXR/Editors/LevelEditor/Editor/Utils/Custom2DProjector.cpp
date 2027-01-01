// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils/Custom2DProjector.cpp

#include "../UI_LevelMain.h"
#include "../../Scene/Scene.h"
#include "../Entry/StaticObject/SceneObject.h"
#include "../../../xrECore/Editor/EditObject.h"
#include "../../../xrECore/Editor/ImageManager.h"
#include "../../../xrECore/Editor/EditorRenderDevice.h"
#include "Custom2DProjector.h"

CCustom2DProjector::CCustom2DProjector()
{
    name = "";
}

bool CCustom2DProjector::LoadImage(LPCSTR nm)
{
    name = nm;
    Texture.Reset();
    data.clear();
    w = h = 0;
    ImageLib.LoadTextureData(*name, data, w, h);
    return Valid();
}

void CCustom2DProjector::CreateRMFromObjects(const Fbox& box, ObjectList& lst)
{
    Projection.Reset();
    Bounds = box;
    mesh.clear();
    for (ObjectIt it = lst.begin(); it != lst.end(); it++)
    {
        CSceneObject*    S = (CSceneObject*)(*it);
        CEditableObject* O = S->GetReference();
        if (!O)
            continue;

        Fmatrix T;
        S->GetFullTransformToWorld(T);
        mesh.reserve(mesh.size() + S->GetFaceCount() * 3);
        for (const auto& Mesh : O->Meshes())
        {
            for (u32 f_id = 0; f_id != Mesh.Faces().size(); f_id++)
            {
                Vertex v = {};
                v.Color = 0xffffffff;
                v.Normal.set(0, 1, 0);
                for (int k = 0; k < 3; k++)
                {
                    T.transform_tiny(v.Position, Mesh.Vertices()[Mesh.Faces()[f_id].pv[k].pindex]);
                    v.UV.x = GetUFromX(v.Position.x, box);
                    v.UV.y = GetVFromZ(v.Position.z, box);
                    mesh.push_back(v);
                }
            }
        }
    }
}

void CCustom2DProjector::Render(CEditorRenderDevice& Graphics, bool blended)
{
    if (!Valid() || !Graphics.Recording || mesh.empty() || mesh.size() > UINT_MAX / sizeof(Vertex))
        return;
    if (!Texture)
        CreateShader();
    if (!Texture)
    {
        Msg("! SDK: failed to upload detail mask %s", *name);
        return;
    }
    if (!Projection)
    {
        D3D11_BUFFER_DESC Desc = {};
        Desc.ByteWidth = UINT(mesh.size() * sizeof(Vertex));
        Desc.Usage = D3D11_USAGE_IMMUTABLE;
        Desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA Initial = { mesh.data(), 0, 0 };
        if (FAILED(Graphics.Device->CreateBuffer(&Desc, &Initial, &Projection)))
            return;
    }
    Fcolor Color;
    Color.set(1.f, 1.f, 1.f, blended ? .5f : 1.f);
    Graphics.SetOverlay(Color);
    if (!Graphics.ApplyTransform(Fidentity, Bounds))
        return;
    const UINT Stride = sizeof(Vertex), Offset = 0;
    Graphics.Commands->IASetVertexBuffers(0, 1, Projection.GetAddressOf(), &Stride, &Offset);
    Graphics.Commands->PSSetShaderResources(0, 1, Texture.GetAddressOf());
    Graphics.Commands->Draw(UINT(mesh.size()), 0);
    ++Graphics.Draws;
}

void CCustom2DProjector::CreateShader()
{
    if (Valid() && !Texture && data.size() == size_t(w) * h)
        UpdateEditorTexture(*Texture.GetAddressOf(), data.data(), w, h);
}

void CCustom2DProjector::DestroyShader()
{
    Projection.Reset();
    Texture.Reset();
}

void CCustom2DProjector::OnImageChange(PropValue* prop)
{
    LoadImage(*name);
    DestroyShader();
    CreateShader();
}

void CCustom2DProjector::ReloadImage()
{
    LoadImage(*name);
}
