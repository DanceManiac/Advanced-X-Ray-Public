// Roman-n/HybridXRay e9e52c53, ExportSkeleton.cpp and ExportObjectOGF.cpp
#include "EditObject.h"
#include "ExportSkeleton.h"
#include "../../../xrEngine/SkeletonMotions.h"

BOOL g_force16BitTransformQuant = TRUE;
BOOL g_forceFloatTransformQuant = FALSE;
BOOL g_extendedLog = FALSE;
BOOL g_extendedLogPlus = FALSE;

struct bm_item
{
    CKeyQR*     _keysQR;
    CKeyQT8*    _keysQT8;
    CKeyQT16*   _keysQT16;
    CKeyQR_FFT* _keysQR_FFT;
    CKeyQT_FFT* _keys_FFT;   // not needed
    Fvector*    _keysT;
    void        create(u32 len)
    {
        _keysQR     = xr_alloc<CKeyQR>(len);
        _keysQT8    = xr_alloc<CKeyQT8>(len);
        _keysQT16   = xr_alloc<CKeyQT16>(len);
        _keysQR_FFT = xr_alloc<CKeyQR_FFT>(len);
        _keys_FFT   = xr_alloc<CKeyQT_FFT>(len);
        _keysT      = xr_alloc<Fvector>(len);
    }
    void destroy()
    {
        xr_free(_keysQR);
        xr_free(_keysQT8);
        xr_free(_keysQT16);
        xr_free(_keysQR_FFT);
        xr_free(_keys_FFT);
        xr_free(_keysT);
    }
};

bool CEditableObject::PrepareSVKeys(IWriter& F)
{
    if (!!m_SMotionRefs.size() || (SMotionCount() < 1))
    {
        Msg("! ..Object doesn't have own motion");
        return !!m_SMotionRefs.size();
    }


    // Validate before opening chunks or changing the editor pose.
    if (!IsSkeleton() || SMotionCount() > 65535 || (!m_BoneParts.empty() && !VerifyBoneParts()))
        return false;
    for (auto Clip : m_SMotions)
    {
        if (!Clip || Clip->FrameEnd() < Clip->FrameStart() || Clip->FPS() <= 0.f ||
            s64(Clip->FrameEnd()) - Clip->FrameStart() >= 0xffffff ||
            Clip->BoneMotions().size() != m_Bones.size() ||
            (Clip->m_Flags.test(esmRootMover) && !AnimateRootObject(Clip)))
            return false;
        for (size_t Index = 0; Index < m_Bones.size(); ++Index)
            if (Clip->BoneMotions()[Index].name != m_Bones[Index]->Name())
                return false;
    }
    const auto SavedTime = m_SMParam;
    CSMotion* active_motion = ResetSAnimation();

    // Motions
    F.open_chunk(OGF_S_MOTIONS);
    F.open_chunk(0);
    F.w_u32(SMotionCount());
    F.close_chunk();
    int     smot = 1;

    // use global transform
    Fmatrix mGT, mTranslate, mRotate;
    mRotate.setHPB(a_vRotate.y, a_vRotate.x, a_vRotate.z);
    mTranslate.translate(a_vPosition);
    mGT.mul(mTranslate, mRotate);

    if (g_force16BitTransformQuant)
        Msg("~ ..Export 16 bit motions");
    else if (g_forceFloatTransformQuant)
        Msg("& ..Export no compressed motions");
    else
        Msg("= ..Export 8 bit motions");

    for (SMotionIt motion_it = FirstSMotion(); motion_it != LastSMotion(); motion_it++, smot++)
    {
        CSMotion* cur_motion = *motion_it;

        F.open_chunk(smot);
        F.w_stringZ(cur_motion->Name());
        F.w_u32(cur_motion->Length());

        u32      dwLen = cur_motion->Length();
        BoneVec& b_lst = Bones();

        bm_item* items = xr_alloc<bm_item>(b_lst.size());
        for (u32 itm_idx = 0; itm_idx < b_lst.size(); itm_idx++)
            items[itm_idx].create(dwLen);
        Fmatrix ro_anchor;
        ro_anchor.identity();
        for (int frame = cur_motion->FrameStart(); frame <= cur_motion->FrameEnd(); ++frame)
        {
            float t       = (float)frame / cur_motion->FPS();
            int   bone_id = 0;

            for (BoneIt b_it = b_lst.begin(); b_it != b_lst.end(); ++b_it, ++bone_id)
            {
                Fvector T, R;
                if (cur_motion->BoneMotions().size() > bone_id)
                    cur_motion->_Evaluate(bone_id, t, T, R);
                else
                {
                    T = (*b_it)->_Offset();
                    R = (*b_it)->_Rotate();
                }
                (*b_it)->_Update(T, R);

                if (bone_id == 0 && frame == (cur_motion->FrameEnd()))
                {
                    if (g_extendedLogPlus)
                        Msg("* motion [%s] end frame %f,%f,%f", cur_motion->Name(), T.x, T.y, T.z);
                }
            }

            CalculateAnimation(cur_motion);
            if (cur_motion->m_Flags.test(esmRootMover))
            {
                if (frame == cur_motion->FrameStart())
                    GetAnchorForRootObjectAnimation(ro_anchor);

                CalculateRootObjectAnimation(ro_anchor);
            }
            bone_id = 0;
            for (auto b_it = b_lst.begin(); b_it != b_lst.end(); b_it++, bone_id++)
            {
                CBone*  B   = *b_it;
                Fmatrix mat = B->_MTransform();
                if (B->IsRoot())
                    mat.mulA_43(mGT);
                Fquaternion q;
                q.set(mat);
                Fvector& Kt = items[bone_id]._keysT[frame - cur_motion->FrameStart()];

                // Quantize quaternion
                // Translation extent can switch this track to floating point after sampling.
                {
                    CKeyQR_FFT& Kr = items[bone_id]._keysQR_FFT[frame - cur_motion->FrameStart()];
                    Kr.x           = q.x;
                    Kr.y           = q.y;
                    Kr.z           = q.z;
                    Kr.w           = q.w;
                }
                if (!g_forceFloatTransformQuant)
                {   // clang-format off
                    CKeyQR& Kr = items[bone_id]._keysQR[frame - cur_motion->FrameStart()];
                    int	_x = int(q.x * KEY_Quant); clamp(_x, -32767, 32767); Kr.x = (s16)_x;
                    int	_y = int(q.y * KEY_Quant); clamp(_y, -32767, 32767); Kr.y = (s16)_y;
                    int	_z = int(q.z * KEY_Quant); clamp(_z, -32767, 32767); Kr.z = (s16)_z;
                    int	_w = int(q.w * KEY_Quant); clamp(_w, -32767, 32767); Kr.w = (s16)_w;
                }   // clang-format on

                Kt.set(mat.c);   // B->_Offset());
                Kt.mul(a_vScale);
            }
        }
        // free temp storage
        for (int itm_idx = 0; itm_idx < b_lst.size(); ++itm_idx)
        {
            bm_item& BM = items[itm_idx];
            // check T
            R_ASSERT(dwLen);
            Fvector Mt        = {0, 0, 0};
            Fvector Ct        = {0, 0, 0};
            Fvector St        = {0, 0, 0};
            BOOL    t_present = FALSE;
            BOOL    r_present = FALSE;
            Fvector At        = BM._keysT[0];
            Fvector Bt        = BM._keysT[0];
            for (u32 t_idx = 0; t_idx < dwLen; ++t_idx)
            {
                Fvector& t = BM._keysT[t_idx];
                Mt.add(t);
                At.x = _min(At.x, t.x);
                At.y = _min(At.y, t.y);
                At.z = _min(At.z, t.z);
                Bt.x = _max(Bt.x, t.x);
                Bt.y = _max(Bt.y, t.y);
                Bt.z = _max(Bt.z, t.z);
            }
            Mt.div(dwLen);
            Ct.add(Bt, At);
            Ct.mul(0.5f);
            St.sub(Bt, At);
            St.mul(0.5f);
            CKeyQR& R               = BM._keysQR[0];

            bool    bTransform16Bit = false;
            if (g_force16BitTransformQuant || St.magnitude() > 1.5f)
            {
                bTransform16Bit = true;
                if (g_extendedLogPlus)
                    Msg("animation [%s] is 16bit-transform (%f)m", cur_motion->Name(), St.magnitude());
            }

            bool bTransformWithoutCompress = false;
            if (g_forceFloatTransformQuant || St.magnitude() > 1.5f)
            {
                bTransformWithoutCompress = true;
                if (g_extendedLogPlus)
                    Msg("animation [%s] ..Export motions without compress (%f)m", cur_motion->Name(), St.magnitude());
            }

            if (bTransformWithoutCompress)
            {
                CKeyQR_FFT& R = BM._keysQR_FFT[0];
                for (int t_idx = 0; t_idx < dwLen; ++t_idx)
                {
                    Fvector&    t = BM._keysT[t_idx];
                    CKeyQR_FFT& r = BM._keysQR_FFT[t_idx];
                    if (!Mt.similar(t, EPS_L))
                        t_present = TRUE;
                    if ((R.x != r.x) || (R.y != r.y) || (R.z != r.z) || (R.w != r.w))
                        r_present = TRUE;

                    CKeyQT_FFT& Kt = BM._keys_FFT[t_idx];
                    Kt.x1          = t.x;
                    Kt.y1          = t.y;
                    Kt.z1          = t.z;
                }
            }
            else
            {
                for (int t_idx = 0; t_idx < dwLen; ++t_idx)
                {
                    Fvector& t = BM._keysT[t_idx];
                    CKeyQR&  r = BM._keysQR[t_idx];
                    if (!Mt.similar(t, EPS_L))
                        t_present = TRUE;
                    if ((R.x != r.x) || (R.y != r.y) || (R.z != r.z) || (R.w != r.w))
                        r_present = TRUE;

                    if (bTransform16Bit)
                    {
                        CKeyQT16& Kt = BM._keysQT16[t_idx];
                        int       _x = St.x > 0.f ? int(32767.f * (t.x - Ct.x) / St.x) : 0;
                        clamp(_x, -32767, 32767);
                        Kt.x1  = (s16)_x;

                        int _y = St.y > 0.f ? int(32767.f * (t.y - Ct.y) / St.y) : 0;
                        clamp(_y, -32767, 32767);

                        Kt.y1  = (s16)_y;

                        int _z = St.z > 0.f ? int(32767.f * (t.z - Ct.z) / St.z) : 0;
                        clamp(_z, -32767, 32767);
                        Kt.z1 = (s16)_z;
                    }
                    else
                    {
                        CKeyQT8& Kt = BM._keysQT8[t_idx];
                        int      _x = St.x > 0.f ? int(127.f * (t.x - Ct.x) / St.x) : 0;
                        clamp(_x, -128, 127);
                        Kt.x1  = (s16)_x;

                        int _y = St.y > 0.f ? int(127.f * (t.y - Ct.y) / St.y) : 0;
                        clamp(_y, -128, 127);

                        Kt.y1  = (s16)_y;

                        int _z = St.z > 0.f ? int(127.f * (t.z - Ct.z) / St.z) : 0;
                        clamp(_z, -128, 127);
                        Kt.z1 = (s16)_z;
                    }
                }
            }

            if (bTransform16Bit)
                St.div(32767.f);
            else
                St.div(127.f);

            // save
            F.w_u8(u8((t_present ? flTKeyPresent : 0) | (r_present ? 0 : flRKeyAbsent) | (bTransform16Bit ? flTKey16IsBit : 0) | (bTransformWithoutCompress ? flTKeyFFT_Bit : 0)));
            if (r_present)
            {
                if (bTransformWithoutCompress)
                {
                    F.w_u32(crc32(BM._keysQR_FFT, dwLen * sizeof(CKeyQR_FFT)));
                    F.w(BM._keysQR_FFT, dwLen * sizeof(CKeyQR_FFT));
                }
                else
                {
                    F.w_u32(crc32(BM._keysQR, dwLen * sizeof(CKeyQR)));
                    F.w(BM._keysQR, dwLen * sizeof(CKeyQR));
                }
            }
            else
            {
                if (bTransformWithoutCompress)
                    F.w(&BM._keysQR_FFT[0], sizeof(BM._keysQR_FFT[0]));
                else
                    F.w(&BM._keysQR[0], sizeof(BM._keysQR[0]));
            }
            if (t_present)
            {
                if (bTransformWithoutCompress)
                {
                    F.w_u32(crc32(BM._keys_FFT, u32(dwLen * sizeof(CKeyQT_FFT))));
                    F.w(BM._keys_FFT, dwLen * sizeof(CKeyQT_FFT));
                }
                else
                {
                    if (bTransform16Bit)
                    {
                        F.w_u32(crc32(BM._keysQT16, u32(dwLen * sizeof(CKeyQT16))));
                        F.w(BM._keysQT16, dwLen * sizeof(CKeyQT16));
                    }
                    else
                    {
                        F.w_u32(crc32(BM._keysQT8, u32(dwLen * sizeof(CKeyQT8))));
                        F.w(BM._keysQT8, dwLen * sizeof(CKeyQT8));
                    }
                    F.w_fvector3(St);
                    F.w_fvector3(Ct);
                }
            }
            else
            {
                F.w_fvector3(Mt);
            }
            BM.destroy();
        }
        xr_free(items);

        F.close_chunk();

    }
    F.close_chunk();

    // restore active motion
    ResetSAnimation();
    SetActiveSMotion(active_motion);
    m_SMParam = SavedTime;
    if (active_motion)
        Evaluate(*active_motion, m_SMParam.t_current);
    return true;
}

bool CEditableObject::PrepareSVDefs(IWriter& F)
{
    if (!IsAnimated())
    {
        Msg("! Object doesn't have any motion or motion refs.");
        return false;
    }
    bool bRes = true;



    if (m_SMotionRefs.size())
    {
        F.open_chunk(OGF_S_MOTION_REFS2);
        F.w_u32(m_SMotionRefs.size());
        for (u32 i = 0; i < m_SMotionRefs.size(); ++i)
            F.w_stringZ(m_SMotionRefs[i].c_str());

        F.close_chunk();

    }
    else
    {
        // save smparams
        F.open_chunk(OGF_S_SMPARAMS);
        F.w_u16(xrOGF_SMParamsVersion);
        // bone parts
        BPVec& bp_lst = BoneParts();
        if (bp_lst.size())
        {
            if (VerifyBoneParts())
            {
                F.w_u16((u16)bp_lst.size());
                for (BPIt bp_it = bp_lst.begin(); bp_it != bp_lst.end(); ++bp_it)
                {
                    xr_string Alias = bp_it->alias.c_str();
                    _strlwr_s(Alias.data(), Alias.size() + 1);
                    F.w_stringZ(Alias.c_str());
                    F.w_u16((u16)bp_it->bones.size());
                    for (int i = 0; i < int(bp_it->bones.size()); ++i)
                    {
                        F.w_stringZ(bp_it->bones[i].c_str());
                        int idx = FindBoneByNameIdx(bp_it->bones[i].c_str());
                        VERIFY(idx >= 0);
                        F.w_u32(idx);
                    }
                }
            }
            else
            {
                Msg("! Invalid bone parts (missing or duplicate bones).");
                bRes = false;
            }
        }
        else
        {
            F.w_u16(1);
            F.w_stringZ("default");
            F.w_u16((u16)BoneCount());
            for (int i = 0; i < BoneCount(); i++)
            {
                F.w_stringZ(m_Bones[i]->Name());
                F.w_u32(i);
            }
        }

        // motion defs
        SMotionVec& sm_lst = SMotions();
        F.w_u16((u16)sm_lst.size());
        for (SMotionIt motion_it = FirstSMotion(); motion_it != LastSMotion(); ++motion_it)
        {
            CSMotion* motion = *motion_it;
            u16 BoneOrPart = motion->m_BoneOrPart;
            // verify
            if (!motion->m_Flags.is(esmFX))
            {
                if (!((motion->m_BoneOrPart == BI_NONE) || (motion->m_BoneOrPart < (bp_lst.empty() ? 1 : int(bp_lst.size())))))
                {
                    BoneOrPart = BI_NONE;
                    Msg("! Invalid Bone Part of motion: '%s'. Reset to all bones.", motion->Name());
                }
            }
            if (bRes)
            {
                // export
                F.w_stringZ(motion->Name());
                F.w_u32(motion->m_Flags.get());
                F.w_u16(BoneOrPart);
                F.w_u16(u16(motion_it - sm_lst.begin()));
                F.w_float(motion->fSpeed);
                F.w_float(motion->fPower);
                F.w_float(motion->fAccrue);
                F.w_float(motion->fFalloff);

                u32 sz = motion->marks.size();
                F.w_u32(sz);
                for (u32 i = 0; i < sz; ++i)
                {
                    motion->marks[i].Save(&F);
                }

            }
        }

        F.close_chunk();
    }


    return bRes;
}

bool CEditableObject::PrepareOMF(IWriter& F)
{
    if (!PrepareSVKeys(F))
        return false;
    if (!PrepareSVDefs(F))
        return false;
    return true;
}
//----------------------------------------------------


bool CEditableObject::ExportOMF(LPCSTR Filename)
{
    CMemoryWriter F;
    return Filename && *Filename && m_SMotionRefs.empty() && PrepareOMF(F) && F.save_to(Filename);
}

