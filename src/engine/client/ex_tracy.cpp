#include "ex_tracy.h"

#include <engine/shared/config.h>

#if defined(EXCLIENT_TRACY_ENABLED)
#include <tracy/Tracy.hpp>
#endif

namespace ex_tracy
{
	bool Enabled()
	{
#if defined(EXCLIENT_TRACY_ENABLED)
		return g_Config.m_ExTracy != 0;
#else
		return false;
#endif
	}

	void MarkFrame()
	{
#if defined(EXCLIENT_TRACY_ENABLED)
		if(Enabled())
			tracy::Profiler::SendFrameMark(nullptr);
#endif
	}
} // namespace ex_tracy
