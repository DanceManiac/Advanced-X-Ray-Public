// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Utils/Custom2DProjector.h
#pragma once
#include "../../../xrECore/Editor/EditorTexture.h"
#include "../../../xrECore/Editor/EditMesh.h"

class CCustom2DProjector
{
protected:
    EditorTexture Texture;
    Microsoft::WRL::ComPtr<ID3D11Buffer> Projection;
    Fbox Bounds;
    u32 w = 0, h = 0;
    using Vertex = st_RenderVertex;
    U32Vec     data;
    DEFINE_VECTOR(Vertex, TVertVec, TVertIt);
    TVertVec mesh;


public:
    void OnImageChange(PropValue* prop);

public:
    shared_str name;

public:
    CCustom2DProjector();
    IC bool Valid()
    {
        return (w > 0) && (h > 0) && (!!data.size());
    }
    IC void Clear()
    {
        name = "";
        w    = 0;
        h    = 0;
        data.clear();
        mesh.clear();
        DestroyShader();
    }
    bool      LoadImage(LPCSTR nm);
    void      ReloadImage();
    void      CreateRMFromObjects(const Fbox& box, ObjectList& lst);
    void      Render(CEditorRenderDevice& Graphics, bool blended);
    void      CreateShader();
    void      DestroyShader();
    IC LPCSTR GetName()
    {
        return *name;
    }
    IC bool GetColor(u32& color, int U, int V)
    {
        if (Valid() && U >= 0 && V >= 0 && (U < (int)w) && (V < (int)h))
        {
            color = data[V * w + U];
            return true;
        }
        return false;
    }
    IC float GetUFromX(float x, const Fbox& box)
    {
        R_ASSERT(Valid());
        return (x - box.min.x) / (box.max.x - box.min.x);
    }
    IC int GetPixelUFromX(float x, const Fbox& box)
    {
        int U = iFloor(GetUFromX(x, box) * (w - 1) + 0.5f);
        if (U < 0)
            U = 0;
        return U;
    }
    IC float GetVFromZ(float z, const Fbox& box)
    {
        R_ASSERT(Valid());
        return 1.f - (z - box.min.z) / (box.max.z - box.min.z);
    }
    IC int GetPixelVFromZ(float z, const Fbox& box)
    {
        int V = iFloor(GetVFromZ(z, box) * (h - 1) + 0.5f);
        if (V < 0)
            V = 0;
        return V;
    }
};
