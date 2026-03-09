#include "tasnet_training_worker.h"

#include <algorithm>
#include <chrono>

CTasTrainingWorker::CTasTrainingWorker() :
	m_pTrainer(nullptr),
	m_Stop(false),
	m_Initialized(false),
	m_Active(false),
	m_HasNewStats(false),
	m_PendingEpisodes(0),
	m_BatchSize(1)
{
}

CTasTrainingWorker::~CTasTrainingWorker()
{
	Shutdown();
}

void CTasTrainingWorker::Init(CTasRLTrainer *pTrainer, int BatchSize)
{
	Shutdown();

	m_pTrainer = pTrainer;
	m_Stop = false;
	m_Initialized = m_pTrainer != nullptr;
	m_Active = false;
	m_HasNewStats = false;
	m_PendingEpisodes = 0;
	m_BatchSize = std::max(1, BatchSize);
	m_LastBatchStats = CTasRLTrainingStats();
	m_TotalStats = CTasRLTrainingStats();

	if(!m_Initialized)
		return;

	m_Thread = std::thread(&CTasTrainingWorker::ThreadMain, this);
}

void CTasTrainingWorker::Shutdown()
{
	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		m_Stop = true;
		m_PendingEpisodes = 0;
	}
	m_Condition.notify_all();

	if(m_Thread.joinable())
		m_Thread.join();

	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		m_pTrainer = nullptr;
		m_Stop = false;
		m_Initialized = false;
		m_Active = false;
		m_HasNewStats = false;
		m_PendingEpisodes = 0;
		m_BatchSize = 1;
		m_LastBatchStats = CTasRLTrainingStats();
		m_TotalStats = CTasRLTrainingStats();
	}
}

void CTasTrainingWorker::QueueEpisodes(int Episodes)
{
	if(Episodes <= 0)
		return;

	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		if(!m_Initialized)
			return;
		m_PendingEpisodes += Episodes;
	}
	m_Condition.notify_all();
}

void CTasTrainingWorker::ClearQueue()
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	m_PendingEpisodes = 0;
}

void CTasTrainingWorker::SetBatchSize(int BatchSize)
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	m_BatchSize = std::max(1, BatchSize);
}

bool CTasTrainingWorker::IsInitialized() const
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	return m_Initialized;
}

bool CTasTrainingWorker::IsActive() const
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	return m_Initialized && (m_Active || m_PendingEpisodes > 0);
}

int CTasTrainingWorker::PendingEpisodes() const
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	return m_PendingEpisodes;
}

bool CTasTrainingWorker::FetchLatestStats(CTasRLTrainingStats &OutStats)
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	if(!m_HasNewStats)
		return false;

	OutStats = m_LastBatchStats;
	m_HasNewStats = false;
	return true;
}

CTasRLTrainingStats CTasTrainingWorker::TotalStats() const
{
	std::lock_guard<std::mutex> Lock(m_Mutex);
	return m_TotalStats;
}

void CTasTrainingWorker::ThreadMain()
{
	int EmptyBatchesInRow = 0;

	for(;;)
	{
		int BatchEpisodes = 0;
		CTasRLTrainer *pTrainer = nullptr;

		{
			std::unique_lock<std::mutex> Lock(m_Mutex);
			m_Condition.wait(Lock, [this]() {
				return m_Stop || (m_Initialized && m_PendingEpisodes > 0);
			});

			if(m_Stop)
				break;

			if(!m_Initialized || !m_pTrainer || m_PendingEpisodes <= 0)
				continue;

			BatchEpisodes = std::min(m_PendingEpisodes, m_BatchSize);
			m_Active = true;
			pTrainer = m_pTrainer;
		}

		CTasRLTrainingStats BatchStats;
		bool Ok = pTrainer->TrainEpisodes(BatchEpisodes, BatchStats);

		{
			std::lock_guard<std::mutex> Lock(m_Mutex);

			if(m_Stop)
				break;

			if(!Ok || BatchStats.m_Episodes <= 0)
			{
				EmptyBatchesInRow++;
				m_LastBatchStats = CTasRLTrainingStats();
				m_HasNewStats = true;

				if(EmptyBatchesInRow >= 8)
				{
					m_PendingEpisodes = std::max(0, m_PendingEpisodes - 1);
					EmptyBatchesInRow = 0;
				}

				m_Active = m_PendingEpisodes > 0;
			}
			else
			{
				EmptyBatchesInRow = 0;

				m_PendingEpisodes = std::max(0, m_PendingEpisodes - BatchStats.m_Episodes);
				m_LastBatchStats = BatchStats;
				m_HasNewStats = true;

				m_TotalStats.m_Episodes += BatchStats.m_Episodes;
				m_TotalStats.m_Successes += BatchStats.m_Successes;
				m_TotalStats.m_TotalDecisionSteps += BatchStats.m_TotalDecisionSteps;
				m_TotalStats.m_TotalTicks += BatchStats.m_TotalTicks;
				m_TotalStats.m_TrainUpdates += BatchStats.m_TrainUpdates;
				m_TotalStats.m_LastEpisodeReward = BatchStats.m_LastEpisodeReward;
				m_TotalStats.m_CurrentEpsilon = BatchStats.m_CurrentEpsilon;
				m_TotalStats.m_ReplaySize = BatchStats.m_ReplaySize;
				m_TotalStats.m_LastEvalSuccessRate = BatchStats.m_LastEvalSuccessRate;
				m_TotalStats.m_BestEvalSuccessRate = BatchStats.m_BestEvalSuccessRate;

				if(m_TotalStats.m_Episodes > 0)
				{
					const float PrevWeight = (float)(m_TotalStats.m_Episodes - BatchStats.m_Episodes);
					const float NewWeight = (float)BatchStats.m_Episodes;
					const float TotalWeight = PrevWeight + NewWeight;
					if(TotalWeight > 0.0f)
					{
						const float PrevAvg = m_TotalStats.m_AverageEpisodeReward;
						const float BatchAvg = BatchStats.m_AverageEpisodeReward;
						m_TotalStats.m_AverageEpisodeReward =
							(PrevAvg * PrevWeight + BatchAvg * NewWeight) / TotalWeight;
					}
				}

				m_Active = m_PendingEpisodes > 0;
			}
		}

		std::this_thread::yield();
	}
}