#pragma once
class xrGameMaterialLibraryInterface;
struct ID3D11Device;
void FillChooseEvents(xrGameMaterialLibraryInterface& Library, ID3D11Device* Device, void (*PreviewSound)(LPCSTR) = nullptr);
void PreviewSoundSource(LPCSTR Name);
bool SampleLightAnimation(LPCSTR Name, float Time, u32& Packed);
void FillModelChooseEvents();
void ClearChooseEvents();
struct xrSDKViewportDraw;
class IRenderVisual;
IRenderVisual* CreateEditorParticles(const xrSDKViewportDraw& Draw, LPCSTR Name);
bool HasEditorParticles(LPCSTR Name);
