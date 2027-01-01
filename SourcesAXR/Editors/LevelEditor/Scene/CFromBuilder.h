// Roman-n/HybridXRay e9e52c53, LevelEditor/Editor/Scene/CFromBuilder.h
#pragma once
#include "mesh_data.h"

class EScene;
class CObjectSpace;
class CEditableObject;
class xrGameMaterialLibraryInterface;
struct CSurface;
struct Shader_xrLC;

BOOL GetStaticCformData(const Fmatrix& Transform, const CEditableObject& Model,
    const xr_vector<CSurface>& Surfaces, xrGameMaterialLibraryInterface& Materials,
    const xr_vector<Shader_xrLC>& Shaders, mesh_build_data& Data);

class CFromBuilder
{
public:
    CFromBuilder() { m_Box.invalidate(); }
    bool build(EScene& Scene);
    bool empty() const { return m_Faces.empty(); }
    void clear()
    {
        m_Box.invalidate();
        m_Vertex.clear();
        m_Faces.clear();
    }
    void Load(CObjectSpace* To, CDB::build_callback cb);
    const auto& Faces() const { return m_Faces; }
    const auto& Vertices() const { return m_Vertex; }
    const Fbox& Bounds() const { return m_Box; }

protected:
    xr_vector<CDB::TRI> m_Faces;
    xr_vector<Fvector> m_Vertex;
    Fbox m_Box;
};
