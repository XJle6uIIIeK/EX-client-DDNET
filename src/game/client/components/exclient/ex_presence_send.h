#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EX_PRESENCE_SEND_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EX_PRESENCE_SEND_H

#include <new>
#include <string>
#include <utility>

enum class EExPresenceSendResult
{
	FAILED,
	UNCHANGED,
	SENT,
};

// 先准备线上消息及握手后的常规缓存；发送拒收或准备失败均保留旧缓存。
// Send 负责将自身失败转为 false；成功后仅移动已备好的字符串，不再分配。
template<typename TBuild, typename TSend>
EExPresenceSendResult TrySendExPresence(std::string &LastBody, bool Hello, bool ForceSend, TBuild &&Build, TSend &&Send)
{
	std::string Body;
	std::string PresenceBody;
	try
	{
		Body = Build(Hello);
		if(!Hello && !ForceSend && Body == LastBody)
			return EExPresenceSendResult::UNCHANGED;
		if(Hello)
			PresenceBody = Build(false);
	}
	catch(const std::bad_alloc &)
	{
		return EExPresenceSendResult::FAILED;
	}
	if(!Send(Body.data(), Body.size()))
		return EExPresenceSendResult::FAILED;
	LastBody = Hello ? std::move(PresenceBody) : std::move(Body);
	return EExPresenceSendResult::SENT;
}

#endif
