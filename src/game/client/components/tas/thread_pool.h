#ifndef GAME_CLIENT_COMPONENTS_TAS_THREAD_POOL_H
#define GAME_CLIENT_COMPONENTS_TAS_THREAD_POOL_H

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

#include <base/system.h>

/**
 * @file thread_pool.h
 * @brief Безопасный Thread Pool с обработкой ошибок
 * 
 * Улучшения над оригиналом:
 * - Timeout для WaitAll (защита от deadlock)
 * - Обработка исключений в задачах
 * - Корректный shutdown без зависаний
 */

namespace tas
{

class CThreadPool
{
public:
	struct CTask
	{
		std::function<void()> m_Fn;
		std::atomic<bool> m_Done;
		std::exception_ptr m_Exception;

		CTask(std::function<void()> Fn) : m_Fn(std::move(Fn)), m_Done(false) {}
	};

private:
	std::vector<std::thread> m_vThreads;
	std::queue<std::shared_ptr<CTask>> m_Tasks;
	std::mutex m_Mutex;
	std::condition_variable m_Condition;
	std::condition_variable m_DoneCv;
	
	std::atomic<bool> m_Stop;
	std::atomic<int> m_ActiveTasks;

public:
	/**
	 * @param NumThreads количество рабочих потоков (0 = auto)
	 */
	explicit CThreadPool(int NumThreads);
	~CThreadPool();

	/**
	 * @brief Отправить задачу в пул
	 * @return shared_ptr на задачу (можно ждать завершения)
	 */
	std::shared_ptr<CTask> Submit(std::function<void()> Task);

	/**
	 * @brief Ждать завершения всех задач с timeout
	 * @param TimeoutMs таймаут в мс (0 = бесконечно)
	 * @return true если все задачи завершены
	 */
	bool WaitAll(int TimeoutMs = 30000);

	int NumThreads() const { return (int)m_vThreads.size(); }
	bool IsStopped() const { return m_Stop.load(); }
};

// --- Реализация (inline для простоты) ---

inline CThreadPool::CThreadPool(int NumThreads) :
	m_Stop(false),
	m_ActiveTasks(0)
{
	if(NumThreads <= 0)
	{
		// Auto-detect: hardware_concurrency, минимум 2
		unsigned int Hw = std::thread::hardware_concurrency();
		NumThreads = std::max(2u, Hw);
	}
	NumThreads = std::min(NumThreads, 16); //上限 16

	for(int i = 0; i < NumThreads; i++)
	{
		m_vThreads.emplace_back([this]() {
			while(true)
			{
				std::shared_ptr<CTask> Task;
				{
					std::unique_lock<std::mutex> Lock(m_Mutex);
					m_Condition.wait(Lock, [this]() {
						return m_Stop.load() || !m_Tasks.empty();
					});
					
					if(m_Stop.load() && m_Tasks.empty())
						return;
					
					if(m_Tasks.empty())
						continue;
					
					Task = m_Tasks.front();
					m_Tasks.pop();
					m_ActiveTasks++;
				}

				// Execute с обработкой исключений
				try
				{
					Task->m_Fn();
					Task->m_Done = true;
				}
				catch(...)
				{
					Task->m_Exception = std::current_exception();
					Task->m_Done = true;
				}

				{
					std::lock_guard<std::mutex> Lock(m_Mutex);
					m_ActiveTasks--;
				}
				m_DoneCv.notify_all();
			}
		});
	}
}

inline CThreadPool::~CThreadPool()
{
	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		m_Stop = true;
	}
	m_Condition.notify_all();

	for(auto &Thread : m_vThreads)
	{
		if(Thread.joinable())
			Thread.join();
	}
}

inline std::shared_ptr<CThreadPool::CTask> CThreadPool::Submit(std::function<void()> Task)
{
	auto pTask = std::make_shared<CTask>(std::move(Task));
	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		m_Tasks.push(pTask);
	}
	m_Condition.notify_one();
	return pTask;
}

inline bool CThreadPool::WaitAll(int TimeoutMs)
{
	std::unique_lock<std::mutex> Lock(m_Mutex);
	
	if(TimeoutMs <= 0)
	{
		// Бесконечное ожидание
		m_DoneCv.wait(Lock, [this]() {
			return m_Tasks.empty() && m_ActiveTasks.load() == 0;
		});
		return true;
	}
	
	// Ожидание с timeout
	auto Deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(TimeoutMs);
	return m_DoneCv.wait_until(Lock, Deadline, [this]() {
		return m_Tasks.empty() && m_ActiveTasks.load() == 0;
	});
}

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_THREAD_POOL_H
