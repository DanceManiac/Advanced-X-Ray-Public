#pragma once

class CFrustum;

// Non-null only for the synchronous editor draw on the AXR render thread.
bool SDKSceneActive();
bool PickSDKScene(const Fvector& Start, const Fvector& Direction, float& Range, Fvector* Normal);
bool SDKViewportActive();
void ReleaseSDKSceneLights();
bool SubmitSDKScene(CFrustum& Frustum);

