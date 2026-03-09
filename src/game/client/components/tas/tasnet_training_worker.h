#ifndef GAME_CLIENT_COMPONENTS_TASNET_TRAINING_WORKER_H
#define GAME_CLIENT_COMPONENTS_TASNET_TRAINING_WORKER_H

#include "tasnet_rl_trainer.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

class CTasTrainingWorker
{
	CTasRLTrainer *m_pTrainer;

	std::thread m_Thread;
	mutable std::mutex m_Mutex;
	std::condition_variable m_Condition;

	bool m_Stop;
	bool m_Initialized;
	bool m_Active;
	bool m_HasNewStats;

	int m_PendingEpisodes;
	int m_BatchSize;

	CTasRLTrainingStats m_LastBatchStats;
	CTasRLTrainingStats m_TotalStats;

	void ThreadMain();

public:
	CTasTrainingWorker();
	~CTasTrainingWorker();

	void Init(CTasRLTrainer *pTrainer, int BatchSize = 1);
	void Shutdown();

	void QueueEpisodes(int Episodes);
	void ClearQueue();
	void SetBatchSize(int BatchSize);

	bool IsInitialized() const;
	bool IsActive() const;
	int PendingEpisodes() const;

	bool FetchLatestStats(CTasRLTrainingStats &OutStats);
	CTasRLTrainingStats TotalStats() const;
};

#endif