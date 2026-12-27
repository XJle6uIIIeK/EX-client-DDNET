#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_FRIEND_LAST_SEEN_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_FRIEND_LAST_SEEN_H

#include "friend_last_seen_data.h"

#include <game/client/component.h>

#include <memory>

class IHttpRequest;
class IHttp;
class IEngine;
class IFriends;
class IStorage;
class CExFriendLastSeenParseJob;

// 缓存和在途输入独立于界面；组件只提供当前接口、开关与时钟。
class CExFriendLastSeenService
{
	using FCreateRequest = std::unique_ptr<IHttpRequest> (*)(const char *);
	CExFriendLastSeenCache m_Cache;
	std::shared_ptr<IHttpRequest> m_pRequest;
	std::shared_ptr<CExFriendLastSeenParseJob> m_pParseJob;
	uint64_t m_TransportRequestId = 0;
	uint64_t m_FriendsRevision = static_cast<uint64_t>(-1);
	FCreateRequest m_pCreateRequest;

public:
	explicit CExFriendLastSeenService(FCreateRequest pCreateRequest) :
		m_pCreateRequest(pCreateRequest) {}
	CExFriendLastSeenService(const CExFriendLastSeenService &) = delete;
	CExFriendLastSeenService &operator=(const CExFriendLastSeenService &) = delete;
	~CExFriendLastSeenService();
	const SExFriendLastSeenEntry *Get(const char *pName, int64_t Now) { return m_Cache.Get(pName, Now); }
	const SExFriendLastSeenEntry *Find(const char *pName) const { return m_Cache.Find(pName); }
	bool Load(IStorage &Storage, int64_t Now);
	bool Save(IStorage &Storage) const;
	void Update(const IFriends &Friends, IEngine &Engine, IHttp &Http, bool Enabled, int64_t Now);
	void CancelRequests() noexcept;
};

class CExFriendLastSeen : public CComponent
{
	CExFriendLastSeenService m_Service;

public:
	CExFriendLastSeen();
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnShutdown() override;
	const SExFriendLastSeenEntry *Get(const char *pName);
	// 头像资料独立于“显示最近在线”开关：离线好友与搜索卡片都要能读到 DDStats 缓存皮肤。
	const SExFriendLastSeenEntry *GetProfile(const char *pName);
};

#endif
