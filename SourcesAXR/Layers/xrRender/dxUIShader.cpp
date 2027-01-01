#include "stdafx.h"
#include "dxUIShader.h"
#ifdef USE_DX11
#include "../../xrEngine/SDKMode.h"
#include "ResourceManager.h"
#include "dxRenderDeviceRender.h"
#endif

string_unordered_map<std::string, ref_shader> g_UIShadersCache;

static ref_shader& GetCachedUIShader(const char* sh, const char* tex)
{
    std::string key{ tex ? tex : "" };
    key += "_";
    key += sh;

    if (const auto it = g_UIShadersCache.find(key); it != g_UIShadersCache.end())
    {
        return it->second;
    }
    else
    {
        auto& shader = g_UIShadersCache[key];
        shader.create(sh, tex);
        return shader;
    }
}

void dxUIShader::Copy(IUIShader&_in)
{
	*this = *((dxUIShader*)&_in);
}

void dxUIShader::create(LPCSTR sh, LPCSTR tex, bool no_cache)
{
    if (no_cache)
    {
#ifdef USE_DX11
        static const bool Editor = IsSDKMode();
        if (Editor && sh && !_strnicmp(sh, "effects\\wallmark", 16))
        {
            auto Resources = dxRenderDeviceRender::Instance().Resources;
            if (Resources->_lua_HasShader(sh))
            {
                hShader._set(Resources->_lua_Create(sh, tex, true));
                return;
            }
        }
#endif
        hShader.create(sh, tex);

    }
    else
    {
        hShader = GetCachedUIShader(sh, tex);
    }
}

/*void dxUIShader::destroy()
{
	hShader.destroy();
}*/