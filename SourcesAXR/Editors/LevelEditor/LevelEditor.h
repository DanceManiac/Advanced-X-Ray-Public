// Roman-n/HybridXRay e9e52c53, LevelEditor/LevelEditor.cpp
#pragma once

// AXR supplies the window, input, DX11 device and frame loop.
extern "C" __declspec(dllexport) bool InitializeUnifiedEditor(LPCSTR ProjectDirectory);
extern "C" __declspec(dllexport) bool FrameUnifiedEditor();
extern "C" __declspec(dllexport) bool CanCloseUnifiedEditor();
extern "C" __declspec(dllexport) void DestroyUnifiedEditor();
