// Roman-n/HybridXRay e9e52c53, ImageManager.h
#pragma once
#include "EThumbnail.h"
struct SSimpleImage
{
    shared_str name;
    DEFINE_VECTOR(U32Vec, DATAVec, DATAIt);
    DATAVec layers;
    u32     w, h, a;
    u32     tag;
    int     LongestEdge() const
    {
        return (w > h) ? w : h;
    }
    int Area() const
    {
        return w * h;
    }
};
IC bool operator==(const SSimpleImage& a, shared_str nm)
{
    return a.name == nm;
}
IC bool operator<(const SSimpleImage& a, const SSimpleImage& b)
{
    return a.name < b.name;
}
DEFINE_VECTOR(SSimpleImage, SSimpleImageVec, SSimpleImageVecIt);


class CEditableObject;
class CImageManager
{
    ID3D11Device* DeviceOverride;
    ID3D11Device* GetDevice() const { return DeviceOverride ? DeviceOverride : xrUIManager::GetDevice(); }

public:
    explicit CImageManager(ID3D11Device* Device = nullptr) : DeviceOverride(Device) {}
    bool WriteTexture(LPCSTR Filename, const U32Vec& Pixels, u32 Width, u32 Height,
        STextureParams::ETFormat Format, bool Cube, bool Mips);
    int GetTexturesRaw(FS_FileSet& Files);
    int GetLocalNewTextures(FS_FileSet& Files);
    xr_string UpdateFileName(xr_string& File);
    bool CreateTextureThumbnail(ETextureThumbnail* Thumb, LPCSTR Name, LPCSTR Path, bool Defaults);
    bool SafeCopyLocalToServer(const FS_FileSet& Files);
    bool SynchronizeTextures(const FS_FileSet* Files = nullptr);
    void RemoveTexture(LPCSTR Name, EItemType Type);
    BOOL CreateSmallerCubeMap(LPCSTR Source, LPCSTR Target);
    BOOL CreateOBJThumbnail(LPCSTR Name, CEditableObject* Object, int Age);
    bool CreateLODTexture(CEditableObject& Object, LPCSTR Name, int Quality);
    bool             WriteAtlas(LPCSTR Filename, const U32Vec& Pixels, u32 Width, u32 Height, STextureParams::ETFormat Format);
    bool             LoadTextureData(LPCSTR src_name, U32Vec& data, u32& w, u32& h, int* age = 0);
    void             MergedTextureRemapUV(float& dest_u, float& dest_v, float src_u, float src_v, const Fvector2& offs, const Fvector2& scale, bool bRotate);
    int              CreateMergedTexture(const RStringVec& src_names, LPCSTR dest_name, STextureParams::ETFormat fmt, int dest_width, int dest_height, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& remap);
    int              CreateMergedTexture(const RStringVec& src_names, LPCSTR dest_name, STextureParams::ETFormat fmt, int dest_width_min, int dest_width_max, int dest_height_min, int dest_height_max, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& remap);
    int              CreateMergedTexture(u32 layer_cnt, SSimpleImageVec& src_images, SSimpleImage& dst_image, int dest_width, int dest_height, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& remap);
    int              CreateMergedTexture(u32 layer_cnt, SSimpleImageVec& src_images, SSimpleImage& dst_image, int dest_width_min, int dest_width_max, int dest_height_min, int dest_height_max, Fvector2Vec& dest_offset, Fvector2Vec& dest_scale, boolVec& dest_rotate, U32Vec& remap);
};

extern CImageManager ImageLib;
