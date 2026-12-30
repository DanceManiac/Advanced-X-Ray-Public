// Roman-n/HybridXRay e9e52c53, DetailModel.h
#ifndef DetailModelH
#define DetailModelH
#pragma once

#include "IRenderDetailModel.h"

class CDetail: public IRender_DetailModel
{
public:
    void         Load(IReader* S);

    virtual void Unload();

    virtual void transfer(Fmatrix& mXform, fvfVertexOut* vDest, u32 C, u16* iDest, u32 iOffset);
    virtual void transfer(Fmatrix& mXform, fvfVertexOut* vDest, u32 C, u16* iDest, u32 iOffset, float du, float dv);
    virtual ~CDetail();
};
#endif
