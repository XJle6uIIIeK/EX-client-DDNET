#ifndef GAME_CLIENT_EXUI_EXUILIFETIME_H
#define GAME_CLIENT_EXUI_EXUILIFETIME_H

#include <memory>

// UI 线程上的借用标记：不延长元素寿命，仅在首次排队时分配。
class CExUiLifetime
{
	std::shared_ptr<const char> m_pToken;

public:
	class CWeakRef
	{
		friend class CExUiLifetime;
		std::weak_ptr<const char> m_pToken;

		explicit CWeakRef(const std::shared_ptr<const char> &pToken) :
			m_pToken(pToken)
		{
		}

	public:
		CWeakRef() = default;
		bool IsAlive() const { return !m_pToken.expired(); }
	};

	CExUiLifetime() = default;
	CExUiLifetime(const CExUiLifetime &) = delete;
	CExUiLifetime &operator=(const CExUiLifetime &) = delete;
	CExUiLifetime(CExUiLifetime &&) = delete;
	CExUiLifetime &operator=(CExUiLifetime &&) = delete;

	CWeakRef WeakRef()
	{
		if(m_pToken == nullptr)
			m_pToken = std::make_shared<const char>(0);
		return CWeakRef(m_pToken);
	}
};

#endif
