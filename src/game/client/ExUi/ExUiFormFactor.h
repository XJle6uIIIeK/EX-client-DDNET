#ifndef GAME_CLIENT_EXUI_EXUIFORMFACTOR_H
#define GAME_CLIENT_EXUI_EXUIFORMFACTOR_H

// 运行时设备形态。手机与平板/展开态折叠屏共用移动系统，但布局不能共用同一套
// 固定比例：短边达到平板阈值时，字号放大与强制单列都会让可用空间反而变少。
enum class EExUiFormFactor
{
	DESKTOP,
	PHONE,
	TABLET,
};

// 逻辑短边阈值，单位与 SDL 窗口逻辑坐标一致。600 以下按手机处理，覆盖常见
// 手机横屏短边；折叠屏展开、平板和 iPad 则进入按宽度自适应的平板布局。
inline constexpr int EX_UI_TABLET_MIN_SHORT_SIDE = 600;

// 形态切换迟滞：折叠屏半展开或桌面窗口拖拽时短边会在阈值附近抖动，
// 进入平板要跨过 640，退回手机要跌破 560，避免每帧反复切换布局与字号。
inline constexpr int EX_UI_TABLET_ENTER_SHORT_SIDE = 640;
inline constexpr int EX_UI_TABLET_EXIT_SHORT_SIDE = 560;

constexpr EExUiFormFactor ExUiResolveFormFactor(bool MobilePlatform, int Width, int Height)
{
	if(!MobilePlatform)
		return EExUiFormFactor::DESKTOP;
	// 图形系统尚未给出尺寸时保持旧的移动端行为，避免首帧闪回桌面布局。
	if(Width <= 0 || Height <= 0)
		return EExUiFormFactor::PHONE;
	const int ShortSide = Width < Height ? Width : Height;
	return ShortSide >= EX_UI_TABLET_MIN_SHORT_SIDE ? EExUiFormFactor::TABLET : EExUiFormFactor::PHONE;
}

constexpr EExUiFormFactor ExUiApplyFormFactorHysteresis(int ShortSide, EExUiFormFactor Current)
{
	if(ShortSide <= 0)
		return Current;
	if(Current == EExUiFormFactor::TABLET)
		return ShortSide > EX_UI_TABLET_EXIT_SHORT_SIDE ? EExUiFormFactor::TABLET : EExUiFormFactor::PHONE;
	return ShortSide >= EX_UI_TABLET_ENTER_SHORT_SIDE ? EExUiFormFactor::TABLET : EExUiFormFactor::PHONE;
}

// Android/鸿蒙窗口尺寸是物理像素，iOS 是逻辑点；先按 SDL 显示缩放折算成
// 逻辑短边，避免 1080p 手机被 600 阈值误判为平板。缩放无效时保持原尺寸。
inline int ExUiLogicalShortSide(int Width, int Height, float DisplayScale)
{
	if(DisplayScale > 0.0f && DisplayScale != 1.0f)
	{
		Width = static_cast<int>(Width / DisplayScale + 0.5f);
		Height = static_cast<int>(Height / DisplayScale + 0.5f);
	}
	if(Width <= 0 || Height <= 0)
		return 0;
	return Width < Height ? Width : Height;
}

// 供 CUi 每帧根据窗口逻辑尺寸刷新。使用内联静态量是为了让只链接 UI 组件的
// 测试目标也能读取，而不必把整个 ui.cpp 拉进链接。
inline EExUiFormFactor &ExUiFormFactorStorage()
{
#if defined(CONF_PLATFORM_ANDROID) || defined(CONF_PLATFORM_IOS) || defined(CONF_PLATFORM_HARMONYOS)
	static EExUiFormFactor s_FormFactor = EExUiFormFactor::PHONE;
#else
	static EExUiFormFactor s_FormFactor = EExUiFormFactor::DESKTOP;
#endif
	return s_FormFactor;
}

inline EExUiFormFactor ExUiFormFactor()
{
	return ExUiFormFactorStorage();
}

inline void ExUiSetFormFactor(EExUiFormFactor FormFactor)
{
	ExUiFormFactorStorage() = FormFactor;
}

// 实时路径：读取上一帧形态做迟滞，ui.cpp 每帧调用后写回结果。
inline EExUiFormFactor ExUiResolveFormFactorForDisplay(bool MobilePlatform, int Width, int Height, float DisplayScale)
{
	if(!MobilePlatform)
		return EExUiFormFactor::DESKTOP;
	const int ShortSide = ExUiLogicalShortSide(Width, Height, DisplayScale);
	if(ShortSide <= 0)
		return ExUiFormFactor() == EExUiFormFactor::DESKTOP ? EExUiFormFactor::PHONE : ExUiFormFactor();
	return ExUiApplyFormFactorHysteresis(ShortSide, ExUiFormFactor());
}

inline bool ExUiMobilePlatform()
{
	return ExUiFormFactor() != EExUiFormFactor::DESKTOP;
}

inline bool ExUiPhoneLayout()
{
	return ExUiFormFactor() == EExUiFormFactor::PHONE;
}

// 手机屏幕物理尺寸小，同一套虚拟尺寸看着明显偏小；平板不需要这层放大。
inline float ExUiMobileScaleBoost()
{
	return ExUiPhoneLayout() ? 1.3f : 1.0f;
}

#endif
