#include "stdafx.h"
#include "compiler.h"
#include "../Public/BuildCForm.h"
//.#include "communicate.h"
#include "../../xrServerEntities/LevelGameDef.h"
#include "level_graph.h"
#include "AIMapExport.h"

IC const Fvector vertex_position(const CLevelGraph::CPosition& Psrc, const Fbox& bb, const SAIParams& params)
{
    Fvector Pdest;
    int     x, z, row_length;
    row_length = iFloor((bb.max.z - bb.min.z) / params.fPatchSize + EPS_L + 1.5f);
    x          = Psrc.xz() / row_length;
    z          = Psrc.xz() % row_length;
    Pdest.x    = float(x) * params.fPatchSize + bb.min.x;
    Pdest.y    = (float(Psrc.y()) / 65535) * (bb.max.y - bb.min.y) + bb.min.y;
    Pdest.z    = float(z) * params.fPatchSize + bb.min.z;
    return (Pdest);
}

struct CNodePositionConverter
{
    IC CNodePositionConverter(const SNodePositionOld& Psrc, hdrNODES& m_header, NodePosition& np);
};

IC CNodePositionConverter::CNodePositionConverter(const SNodePositionOld& Psrc, hdrNODES& m_header, NodePosition& np)
{
    Fvector Pdest;
    Pdest.x = float(Psrc.x) * m_header.size;
    Pdest.y = (float(Psrc.y) / 65535) * m_header.size_y + m_header.aabb.min.y;
    Pdest.z = float(Psrc.z) * m_header.size;
    CompressPosition(np, Pdest, m_header);
    np.y(Psrc.y);
}

//-----------------------------------------------------------------
template<class T> void transfer(const char* name, xr_vector<T>& dest, IReader& F, u32 chunk)
{
    IReader* O     = F.open_chunk(chunk);
    u32      count = O ? (O->length() / sizeof(T)) : 0;
    clMsg("* %16s: %d", name, count);
    if (count)
    {
        dest.reserve(count);
        dest.insert(dest.begin(), (T*)O->pointer(), (T*)O->pointer() + count);
    }
    if (O)
        O->close();
}

extern u32* Surface_Load(char* name, u32& w, u32& h);
extern void Surface_Init();
inline bool Surface_Detect(string_path& F, LPSTR N)
{
    FS.update_path(F, "$game_textures$", strconcat(sizeof(F), F, N, ".dds"));
    FILE* file = fopen(F, "rb");
    if (file)
    {
        fclose(file);
        return true;
    }

    return false;
}

void xrLoad(LPCSTR name, bool draft_mode)
{
    FS.get_path("$level$")->_set((LPSTR)name);
    string256 N;
    if (!draft_mode)
    {
        // shaders
        string_path N;
        FS.update_path(N, "$game_data$", "shaders_xrlc.xr");
        g_shaders_xrlc = xr_new<Shader_xrLC_LIB>();
        g_shaders_xrlc->Load(N);

        // Load CFORM
        {
            strconcat(sizeof(N), N, name, "build.cform");
            IReader* fs = FS.r_open(N);
            R_ASSERT2(fs, N);
            const auto H = LoadBuildCForm(*fs, Level);
            Level.syncronize();
            Msg("* Level CFORM: %dK", Level.memory() / 1024);

            g_rc_faces.resize(H.facecount);
            R_ASSERT(fs->find_chunk(1) == size_t(H.facecount) * sizeof(b_rc_face));
            fs->r(&*g_rc_faces.begin(), g_rc_faces.size() * sizeof(b_rc_face));

            LevelBB.set(H.aabb);
            FS.r_close(fs);
        }

        // Load level data
        {
            strconcat(sizeof(N), N, name, "build.prj");
            IReader* fs = FS.r_open(N);
            IReader* F;

            // Version
            u32      version;
            R_ASSERT(fs && fs->r_chunk(EB_Version, &version));
            R_ASSERT(version == XRCL_CURRENT_VERSION || version + 1 == XRCL_CURRENT_VERSION);

            // Header
            b_params Params;
            fs->r_chunk(EB_Parameters, &Params);

            // Load level data
            transfer("materials", g_materials, *fs, EB_Materials);
            transfer("shaders_xrlc", g_shader_compile, *fs, EB_Shaders_Compile);

            post_process_materials(*g_shaders_xrlc, g_shader_compile, g_materials);

            // process textures
            Status("Processing textures...");
            {
                F             = fs->open_chunk(EB_Textures);
                R_ASSERT(F && F->length() % sizeof(b_texture_real) == 0);
                u32 tex_count = F->length() / sizeof(b_texture_real);
                for (u32 t = 0; t < tex_count; t++)
                {
                    Progress(float(t) / float(tex_count));

                    b_texture_real TEX;
                    F->r(&TEX, sizeof(TEX));

                    b_BuildTexture BT;
                    BT.LoadDescription(TEX);

                    // load thumbnail
                    string128& N         = BT.name;
                    LPSTR      extension = strext(N);
                    if (extension)
                        *extension = 0;

                    xr_strlwr(N);
                    if (0 == xr_strcmp(N, "level_lods"))
                    {
                        // HACK for merged lod textures
                        BT.dwWidth   = 1024;
                        BT.dwHeight  = 1024;
                        BT.bHasAlpha = TRUE;
                        BT.pSurface.Clear();
                    }
                    else
                    {
                        xr_strcat(N, ".thm");
                        IReader* THM = FS.r_open("$game_textures$", N);
                        //						if (!THM)		continue;

                        R_ASSERT2(THM, N);

                        if (strchr(N, '.'))
                            *(strchr(N, '.')) = 0;

                        // version
                        u32 version = 0;
                        R_ASSERT(THM->r_chunk(THM_CHUNK_VERSION, &version));
                        // if( version!=THM_CURRENT_VERSION )	FATAL	("Unsupported version of THM file.");

                        // analyze thumbnail information
                        R_ASSERT(THM->find_chunk(THM_CHUNK_TEXTUREPARAM));
                        THM->r(&BT.THM.fmt, sizeof(STextureParams::ETFormat));
                        BT.THM.flags.assign(THM->r_u32());
                        BT.THM.border_color = THM->r_u32();
                        BT.THM.fade_color   = THM->r_u32();
                        BT.THM.fade_amount  = THM->r_u32();
                        BT.THM.mip_filter   = THM->r_u32();
                        BT.THM.width        = THM->r_u32();
                        BT.THM.height       = THM->r_u32();
                        FS.r_close(THM);
                        BOOL bLOD           = FALSE;
                        if (N[0] == 'l' && N[1] == 'o' && N[2] == 'd' && N[3] == '\\')
                            bLOD = TRUE;

                        // load surface if it has an alpha channel or has "implicit lighting" flag
                        BT.dwWidth   = BT.THM.width;
                        BT.dwHeight  = BT.THM.height;
                        BT.bHasAlpha = BT.THM.HasAlphaChannel();
                        BT.pSurface.Clear();
                        if (!bLOD)
                        {
                            if (BT.bHasAlpha || BT.THM.flags.test(STextureParams::flImplicitLighted))
                            {
                                clMsg("- loading: %s", N);
                                string_path name;
                                R_ASSERT2(Surface_Detect(name, N), "Can't load surface");
                                R_ASSERT2(BT.pSurface.LoadFromFile(name), "Can't load surface");



                                if ((BT.pSurface.GetWidth() != BT.dwWidth) || (BT.pSurface.GetHeight() != BT.dwHeight))
                                {
                                    Msg("! THM doesn't correspond to the texture: %dx%d -> %dx%d", BT.dwWidth, BT.dwHeight, BT.pSurface.GetWidth(), BT.pSurface.GetHeight());
                                    BT.dwWidth = BT.THM.width = BT.pSurface.GetWidth();
                                    BT.dwHeight = BT.THM.height = BT.pSurface.GetHeight();
                                }
                            }
                            else
                            {
                                // Free surface memory
                            }
                        }
                    }

                    // save all the stuff we've created
                    g_textures->push_back(BT);
                }
                F->close();
            }
            FS.r_close(fs);
        }
    }

    //	// Load emitters
    //	{
    //		strconcat			(N,name,"level.game");
    //		IReader				*F = FS.r_open(N);
    //		IReader				*O = 0;
    //		if (0!=(O = F->open_chunk	(AIPOINT_CHUNK))) {
    //			for (int id=0; O->find_chunk(id); id++) {
    //				Emitters.push_back(Fvector());
    //				O->r_fvector3	(Emitters.back());
    //			}
    //			O->close();
    //		}
    //	}
    //
    // Load lights
    {
        strconcat(sizeof(N), N, name, "build.prj");

        IReader* F = FS.r_open(N);
        R_ASSERT2(F, "There is no file 'build.prj'!");
        IReader& fs = *F;

        // Version
        u32      version;
        R_ASSERT(fs.r_chunk(EB_Version, &version));
        R_ASSERT(version == XRCL_CURRENT_VERSION || version + 1 == XRCL_CURRENT_VERSION);

        // Header
        b_params Params;
        fs.r_chunk(EB_Parameters, &Params);

        // Lights (Static)
        {
            F = fs.open_chunk(EB_Light_static);
            b_light_static temp;
            R_ASSERT(F && F->length() % sizeof(temp) == 0);
            u32            cnt = F->length() / sizeof(temp);
            for (u32 i = 0; i < cnt; i++)
            {
                R_Light RL;
                F->r(&temp, sizeof(temp));
                Flight& L = temp.data;
                if (_abs(L.range) > 10000.f)
                {
                    Msg("! BAD light range : %f", L.range);
                    L.range = L.range > 0.f ? 10000.f : -10000.f;
                }

                // type
                constexpr u32 DirectionalLight = 3; // Flight::type in build.prj
                if (L.type == DirectionalLight)
                    RL.type = LT_DIRECT;
                else
                    RL.type = LT_POINT;

                // generic properties
                RL.position.set(L.position);
                RL.direction.normalize_safe(L.direction);
                RL.range        = L.range * 1.1f;
                RL.range2       = RL.range * RL.range;
                RL.attenuation0 = L.attenuation0;
                RL.attenuation1 = L.attenuation1;
                RL.attenuation2 = L.attenuation2;

                RL.amount       = L.diffuse.magnitude_rgb();
                RL.tri[0].set(0, 0, 0);
                RL.tri[1].set(0, 0, 0);
                RL.tri[2].set(0, 0, 0);

                // place into layer
                if (0 == temp.controller_ID)
                    g_lights.push_back(RL);
            }
            F->close();
        }
        auto Project = &fs;
        FS.r_close(Project);
    }

    // Init params
    //	g_AIParams.Init		();

    // Load initial map from the Level Editor
    {
        string_path file_name;
        strconcat(sizeof(file_name), file_name, name, "build.aimap");
        IReader* F = FS.r_open(file_name);
        R_ASSERT2(F, file_name);

        R_ASSERT(F->find_chunk(E_AIMAP_CHUNK_VERSION));
        R_ASSERT(F->r_u16() == E_AIMAP_VERSION);

        R_ASSERT(F->find_chunk(E_AIMAP_CHUNK_BOX) == sizeof(LevelBB));
        F->r(&LevelBB, sizeof(LevelBB));

        R_ASSERT(F->find_chunk(E_AIMAP_CHUNK_PARAMS) == sizeof(g_AIParams));
        F->r(&g_AIParams, sizeof(g_AIParams));

        const auto Size = F->find_chunk(E_AIMAP_CHUNK_NODES);
        R_ASSERT(Size >= sizeof(u32) && g_AIParams.fPatchSize > 0);
        u32 N = F->r_u32();
        R_ASSERT2(N < ((u32(1) << u32(MAX_NODE_BIT_COUNT)) - 2), "Too many nodes!");
        R_ASSERT(N && Size == sizeof(u32) + size_t(N) * (12 + sizeof(u16) + sizeof(SNodePositionOld)));
        g_nodes.resize(N);

        hdrNODES H;
        H.version = XRAI_CURRENT_VERSION;
        H.count   = N + 1;
        H.size    = g_AIParams.fPatchSize;
        H.size_y  = 1.f;
        H.aabb    = LevelBB;

        typedef BYTE NodeLink[3];
        for (u32 i = 0; i < N; i++)
        {
            NodeLink         id;
            u16              pl;
            SNodePositionOld _np;
            NodePosition     np;

            for (int j = 0; j < 4; ++j)
            {
                F->r(&id, 3);
                g_nodes[i].n[j] = u32(id[0]) | (u32(id[1]) << 8) | (u32(id[2]) << 16);
            }

            pl = F->r_u16();
            pvDecompress(g_nodes[i].Plane.n, pl);
            F->r(&_np, sizeof(_np));
            CNodePositionConverter(_np, H, np);
            g_nodes[i].Pos = vertex_position(np, LevelBB, g_AIParams);

            g_nodes[i].Plane.build(g_nodes[i].Pos, g_nodes[i].Plane.n);
        }

        FS.r_close(F);

        /*if (!strstr(Core.Params,"-keep_temp_files"))
            DeleteFile		(file_name);*/
    }
}
