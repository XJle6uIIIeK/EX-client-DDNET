#ifndef ENGINE_CLIENT_INPUT_TSF_H
#define ENGINE_CLIENT_INPUT_TSF_H

#include <base/detect.h>

#include <engine/shared/ex_ime_policy.h>

#if defined(CONF_FAMILY_WINDOWS)
struct ITfThreadMgrEx;
class CExTsfUiElementSink;

// 通过 TSF 接管候选数据与窗口显示；读取失败时请求恢复系统候选窗。
// 仅 MSVC 构建启用，其他 Windows 工具链为空操作。
class CExTsfUiLess
{
public:
	CExTsfUiLess() = default;
	~CExTsfUiLess();
	CExTsfUiLess(const CExTsfUiLess &) = delete;
	CExTsfUiLess &operator=(const CExTsfUiLess &) = delete;

	// 必须在创建窗口的线程调用，且该线程已初始化 COM。
	// pLogLevel 借用现有日志级别，调用方需保证其生命周期覆盖 sink。
	bool Activate(CExImeCandidateState &Candidates, const int *pLogLevel = nullptr);
	void SetTextInputActive(bool Active);
	void Deactivate();
	bool IsActive() const { return m_pThreadMgr != nullptr; }

private:
	ITfThreadMgrEx *m_pThreadMgr = nullptr;
	CExTsfUiElementSink *m_pSink = nullptr;
	CExImeCandidateState *m_pCandidates = nullptr;
	unsigned long m_SinkCookie = 0xffffffffUL;
};
#endif

#endif
