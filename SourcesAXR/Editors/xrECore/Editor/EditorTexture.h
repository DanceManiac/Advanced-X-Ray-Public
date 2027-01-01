#pragma once
#include "../../xrEUI/stdafx.h"
#include <wrl/client.h>

// Toolbar icons are independent of the active game's replacement textures.
using EditorTexture = Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>;
void UpdateEditorTexture(ImTextureID& Texture, const u32* Pixels, UINT Width, UINT Height);
EditorTexture LoadEditorTexture(ID3D11Device* Device, LPCSTR Name);
