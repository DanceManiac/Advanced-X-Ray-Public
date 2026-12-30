// Real WAV from the AXR tree. Exercise the SDK encoder without writing into a project.
#include "../../xrCore/xrCore.h"
#include "../../xrCDB/xrCDB.h"
#include "../../xrSound/Sound.h"
#include <vorbis/vorbisfile.h>

bool ogg_enc(IReader& Wave, IWriter& Output, float Quality, CMemoryWriter& Comment);

static size_t ReadEncoded(void* Buffer, size_t Size, size_t Count, void* Stream)
{
    auto& Data = *static_cast<IReader*>(Stream);
    if (!Size)
        return 0;
    Count = _min(Count, size_t(Data.elapsed()) / Size);
    if (Count)
        Data.r(Buffer, u32(Count * Size));
    return Count;
}

bool CheckSoundEncoding()
{
    FILE* File = fopen("xrGameSpy\\gamespy\\gt2\\gt2action\\sounds\\mine.wav", "rb");
    if (!File)
        return false;
    xr_vector<u8> Bytes;
    u8 Block[4096];
    while (const size_t Read = fread(Block, 1, sizeof(Block), File))
        Bytes.insert(Bytes.end(), Block, Block + Read);
    fclose(File);
    if (Bytes.size() < 44)
        return false;
    CMemoryWriter Metadata, Ogg;
    Metadata.w_u32(OGG_COMMENT_VERSION);
    Metadata.w_float(1.5f);
    Metadata.w_float(250.f);
    Metadata.w_float(0.8f);
    Metadata.w_u32(0);
    Metadata.w_float(180.f);
    IReader Truncated(Bytes.data(), 40);
    if (ogg_enc(Truncated, Ogg, 0.5f, Metadata) || Ogg.size())
        return false;
    IReader Wave(Bytes.data(), Bytes.size());
    if (!ogg_enc(Wave, Ogg, 0.5f, Metadata))
        return false;

    IReader Output(Ogg.pointer(), Ogg.size());
    OggVorbis_File Decoded = {};
    ov_callbacks Callbacks = { ReadEncoded, nullptr, nullptr, nullptr };
    if (ov_open_callbacks(&Output, &Decoded, nullptr, 0, Callbacks))
        return false;
    const vorbis_comment* Tags = ov_comment(&Decoded, -1);
    const vorbis_info* Format = ov_info(&Decoded, -1);
    bool Valid = Format && Format->channels == 1 && Format->rate == 22050 &&
        Tags && Tags->comments == 1 && Tags->comment_lengths[0] == int(Metadata.size()) &&
        !memcmp(Tags->user_comments[0], Metadata.pointer(), Metadata.size());
    int Section = 0;
    long Samples = 0;
    long Got = 0;
    char PCM[4096];
    while ((Got = ov_read(&Decoded, PCM, sizeof(PCM), 0, 2, 1, &Section)) > 0)
        Samples += Got / 2;
    ov_clear(&Decoded);
    printf("SDK sound: %u bytes, %ld samples, binary comment %s\n", Ogg.size(), Samples, Valid ? "PASS" : "FAIL");
    return Valid && !Got && Samples > 0;
}
