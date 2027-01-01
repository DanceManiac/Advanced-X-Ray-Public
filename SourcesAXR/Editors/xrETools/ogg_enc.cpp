/********************************************************************
 *                                                                  *
 * THIS FILE IS PART OF THE OggVorbis SOFTWARE CODEC SOURCE CODE.   *
 * USE, DISTRIBUTION AND REPRODUCTION OF THIS LIBRARY SOURCE IS     *
 * GOVERNED BY A BSD-STYLE SOURCE LICENSE INCLUDED WITH THIS SOURCE *
 * IN 'COPYING'. PLEASE READ THESE TERMS BEFORE DISTRIBUTING.       *
 *                                                                  *
 * THE OggVorbis SOURCE CODE IS (C) COPYRIGHT 1994-2007             *
 * by the Xiph.Org Foundation http://www.xiph.org/                  *
 *                                                                  *
 ********************************************************************

 function: simple example encoder
 last mod: $Id: encoder_example.c 16037 2009-05-26 21:10:58Z xiphmont $

 ********************************************************************/
// AXR libvorbis examples/encoder_example.c, with HybridXRay xrETools/ogg_enc.cpp
// binary comment and SDK memory streams in place of stdin/stdout.
#include "../../xrCore/xrCore.h"
#include <mmsystem.h>
#include <vorbis/vorbisenc.h>

static bool ReadWave(IReader& Wave, int& Channels, int& Rate, int& Bits, int& Format, int& Bytes)
{
    if (Wave.elapsed() < 12 || Wave.r_u32() != mmioFOURCC('R','I','F','F'))
        return false;
    const u32 Length = Wave.r_u32();
    if (Length < 4 || Length > u32(Wave.elapsed()) || Wave.r_u32() != mmioFOURCC('W','A','V','E'))
        return false;
    const u32 End = Length + 8;
    while (u32(Wave.tell()) + 8 <= End)
    {
        const u32 Id = Wave.r_u32();
        const u32 Size = Wave.r_u32();
        if (Size > End - Wave.tell())
            return false;
        const u32 Next = Wave.tell() + Size + (Size & 1);
        if (Id == mmioFOURCC('f','m','t',' '))
        {
            if (Size < 16)
                return false;
            Format = Wave.r_u16();
            Channels = Wave.r_u16();
            Rate = Wave.r_u32();
            Wave.advance(4);
            const u16 Align = Wave.r_u16();
            Bits = Wave.r_u16();
            if ((Channels != 1 && Channels != 2) || Rate < 8000 || Rate > 192000 ||
                Align != Channels * Bits / 8 ||
                !((Format == 1 && (Bits == 8 || Bits == 16 || Bits == 24 || Bits == 32)) ||
                  (Format == 3 && Bits == 32)))
                return false;
        }
        if (Id == mmioFOURCC('d','a','t','a'))
        {
            Bytes = Size;
            return Channels && Size && Size % (Channels * Bits / 8) == 0;
        }
        if (Next > End)
            return false;
        Wave.seek(Next);
    }
    return false;
}

bool ogg_enc(IReader& Wave, IWriter& Output, float Quality, CMemoryWriter& Comment)
{
    int Channels = 0, Rate = 0, Bits = 0, Format = 0, Bytes = 0;
    if (!ReadWave(Wave, Channels, Rate, Bits, Format, Bytes) || !_valid(Quality))
        return false;

    vorbis_info Info = {};
    vorbis_info_init(&Info);
    vorbis_dsp_state State = {};
    vorbis_block Block = {};
    ogg_stream_state Stream = {};
    vorbis_comment Tags = {};
    char* Payload = reinterpret_cast<char*>(Comment.pointer());
    int Length = Comment.size();
    Tags.user_comments = &Payload;
    Tags.comment_lengths = &Length;
    Tags.comments = 1;

    const bool Success = [&]()
    {
        if (vorbis_encode_init_vbr(&Info, Channels, Rate, Quality) ||
            vorbis_analysis_init(&State, &Info) || vorbis_block_init(&State, &Block) ||
            ogg_stream_init(&Stream, 0))
            return false;
        ogg_packet Header, Comments, Codebooks;
        if (vorbis_analysis_headerout(&State, &Tags, &Header, &Comments, &Codebooks) ||
            ogg_stream_packetin(&Stream, &Header) || ogg_stream_packetin(&Stream, &Comments) ||
            ogg_stream_packetin(&Stream, &Codebooks))
            return false;
        ogg_page Page;
        auto WritePage = [&]()
        {
            Output.w(Page.header, Page.header_len);
            Output.w(Page.body, Page.body_len);
        };
        while (ogg_stream_flush(&Stream, &Page))
            WritePage();

        int Remaining = Bytes / (Channels * Bits / 8);
        while (true)
        {
            const int Count = _min(1024, Remaining);
            float** Buffer = vorbis_analysis_buffer(&State, Count);
            for (int Frame = 0; Frame < Count; ++Frame)
            {
                for (int Index = 0; Index < Channels; ++Index)
                {
                    float Value;
                    if (Format == 3)
                        Value = Wave.r_float();
                    else if (Bits == 8)
                        Value = (int(Wave.r_u8()) - 128) / 128.f;
                    else if (Bits == 16)
                        Value = Wave.r_s16() / 32768.f;
                    else if (Bits == 24)
                    {
                        const int Low = Wave.r_u16();
                        Value = (Low + int(Wave.r_s8()) * 65536) / 8388608.f;
                    }
                    else
                        Value = Wave.r_s32() / 2147483648.f;
                    if (!_valid(Value))
                        return false;
                    Buffer[Index][Frame] = Value;
                }
            }
            Remaining -= Count;
            if (vorbis_analysis_wrote(&State, Count))
                return false;
            while (vorbis_analysis_blockout(&State, &Block) == 1)
            {
                if (vorbis_analysis(&Block, nullptr) || vorbis_bitrate_addblock(&Block))
                    return false;
                ogg_packet Packet;
                while (vorbis_bitrate_flushpacket(&State, &Packet) == 1)
                {
                    if (ogg_stream_packetin(&Stream, &Packet))
                        return false;
                    while (ogg_stream_pageout(&Stream, &Page))
                    {
                        WritePage();
                        if (ogg_page_eos(&Page))
                            return Output.valid();
                    }
                }
            }
            if (!Count)
                return false;
        }
    }();
    if (Stream.body_data)
        ogg_stream_clear(&Stream);
    if (Block.vd)
        vorbis_block_clear(&Block);
    if (State.vi)
        vorbis_dsp_clear(&State);
    vorbis_info_clear(&Info);
    return Success;
}
