#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_PREDICTED_EVENT_QUEUE_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_PREDICTED_EVENT_QUEUE_H

#include <game/client/prediction/gameworld.h>

#include <cstdint>
#include <vector>

inline bool ExPredictedEventExpired(const CGameWorld::CPredictedEvent &Event, int Tick, int TickSpeed)
{
	return static_cast<int64_t>(Tick) - Event.m_Tick > 3LL * TickSpeed;
}

inline void ExPruneHandledPredictedEvents(std::vector<CGameWorld::CPredictedEvent> &vEvents, int Tick, int TickSpeed)
{
	std::erase_if(vEvents, [Tick, TickSpeed](const CGameWorld::CPredictedEvent &Event) {
		return !Event.HasValidPosition() || (Event.m_Handled && ExPredictedEventExpired(Event, Tick, TickSpeed));
	});
}

template<typename F>
void ExProcessPredictedEvents(std::vector<CGameWorld::CPredictedEvent> &vEvents, int Tick, int TickSpeed, F &&HandleEvent)
{
	// 回调返回 false 时丢弃事件；其余事件按原顺序压缩，避免逐项 erase 搬移整个尾部。
	auto Write = vEvents.begin();
	for(auto Read = vEvents.begin(); Read != vEvents.end(); ++Read)
	{
		if(!Read->HasValidPosition())
			continue;
		if(!Read->m_Handled && Read->m_Tick <= Tick)
		{
			if(!HandleEvent(*Read))
				continue;
			Read->m_Handled = true;
		}
		else if(ExPredictedEventExpired(*Read, Tick, TickSpeed))
			continue;

		if(Write != Read)
			*Write = *Read;
		++Write;
	}
	vEvents.erase(Write, vEvents.end());
}

template<typename F>
[[nodiscard]] bool ExFinishRegularPredictionTick(CGameWorld &World, CGameWorld &RegularWorld, int FinalTickRegular, F &&HandleEvents, bool SaveRegularWorld = true)
{
	const int Tick = World.GameTick();
	if(Tick > FinalTickRegular)
		return true;

	HandleEvents(Tick);
	// 快速输入外推结束后会恢复这个副本，常规末 tick 的已播放记录也要一起保存。
	return Tick != FinalTickRegular || !SaveRegularWorld || RegularWorld.CopyWorldClean(&World);
}

#endif
