#pragma once

// Keep UI layout, input and clipping in the same native viewport for this draw pass.
class CScopedNativeUiViewport
{
	inline static thread_local int s_Depth = 0;

public:
	CScopedNativeUiViewport() { ++s_Depth; }
	~CScopedNativeUiViewport() { --s_Depth; }
	CScopedNativeUiViewport(const CScopedNativeUiViewport &) = delete;
	CScopedNativeUiViewport &operator=(const CScopedNativeUiViewport &) = delete;
	static bool Active() { return s_Depth > 0; }
};
