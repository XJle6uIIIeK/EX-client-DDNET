#ifndef ENGINE_CLIENT_EX_TRACY_H
#define ENGINE_CLIENT_EX_TRACY_H

// Tracy 集成入口：构建期开关 EXCLIENT_ENABLE_TRACY 决定是否链接 Tracy 客户端库；
// 运行时配置 ex_tracy（默认关）决定是否真正发出标记。宏在调用点统一书写，
// 任一层关闭时为空转（禁用路径的头文件不依赖 Tracy 头）。

#include <cstdint>

namespace ex_tracy
{
	// 运行时总开关：构建未启用 Tracy 时恒为 false；实现见 ex_tracy.cpp。
	bool Enabled();
	// 避开 Tracy 的 FrameMark 宏名（开启时同名声明会被展开破坏），内部转发到 Profiler。
	void MarkFrame();
} // namespace ex_tracy

#if defined(EXCLIENT_TRACY_ENABLED)
#include <tracy/Tracy.hpp>
namespace ex_tracy
{
	// 条件构造区：Enabled() 为 false 时对象为空转（连静态源位置都不取），
	// 保证 ex_tracy=0 时近零开销；为 true 时内部即 Tracy 的 ScopedZone。
	struct CScopedZone
	{
		tracy::ScopedZone *m_pImpl = nullptr;
		// 源位置由宏给出（每调用点静态常量），Tracy 按指针身份去重溯源，
		// 必须是静态存储期；栈/成员对象在区结束后即失效。
		explicit CScopedZone(const tracy::SourceLocationData *pLoc)
		{
			if(Enabled())
				m_pImpl = new tracy::ScopedZone(pLoc);
		}
		~CScopedZone()
		{
			delete m_pImpl;
		}
		CScopedZone(const CScopedZone &) = delete;
		CScopedZone &operator=(const CScopedZone &) = delete;
	};
} // namespace ex_tracy
#define EX_TRACY_ZONE(NAME) \
	static constexpr ::tracy::SourceLocationData _ex_sl_##__LINE__{NAME, "", __FILE__, __LINE__, 0}; \
	::ex_tracy::CScopedZone _ex_tracy_zone_##__LINE__ { &_ex_sl_##__LINE__ }
#define EX_TRACY_FRAME_MARK() ::ex_tracy::MarkFrame()
#else
#define EX_TRACY_ZONE(NAME) ((void)0)
#define EX_TRACY_FRAME_MARK() ((void)0)
#endif

#endif // ENGINE_CLIENT_EX_TRACY_H
