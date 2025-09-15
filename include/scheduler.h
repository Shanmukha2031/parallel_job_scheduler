#pragma once

#include "job.h"
#include "resource_manager.h"
#include <queue>
#include <thread>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <atomic>
#include <future>

namespace job_scheduler {

enum class SchedulingAlgorithm {
    FIRST_COME_FIRST_SERVE,
    PRIORITY,
    ROUND_ROBIN,
    SHORTEST_JOB_FIRST
};

class JobScheduler {
public:
    JobScheduler();
    explicit JobScheduler(size_t max_workers);
    JobScheduler(size_t max_workers, SchedulingAlgorithm algorithm);
    ~JobScheduler();
    
    // Scheduler control
    void start();
    void stop();
    void pause();
    void resume();
    bool isRunning() const;
    
    // Job management
    std::string submitJob(std::unique_ptr<Job> job);
    std::string submitJob(const std::string& id, JobPriority priority, std::function<void()> func);
    bool cancelJob(const std::string& job_id);
    JobStatus getJobStatus(const std::string& job_id) const;
    
    // Scheduling configuration
    void setSchedulingAlgorithm(SchedulingAlgorithm algorithm);
    void setMaxWorkers(size_t max_workers);
    void setResourceManager(std::shared_ptr<ResourceManager> resource_manager);
    
    // Job queries
    size_t getQueueSize() const;
    size_t getRunningJobsCount() const;
    std::vector<std::string> getRunningJobs() const;
    std::vector<std::string> getPendingJobs() const;
    std::vector<std::string> getFailedJobs() const;
    
    // Metrics and monitoring
    struct SchedulerMetrics {
        size_t total_jobs_submitted;
        size_t total_jobs_completed;
        size_t total_jobs_failed;
        size_t queue_size;
        size_t running_jobs;
        double average_wait_time_ms;
        double average_execution_time_ms;
        double throughput_jobs_per_second;
        double resource_utilization;
    };
    
    SchedulerMetrics getMetrics() const;
    void resetMetrics();
    
    // Dependency management
    void resolveDependencies(const std::string& completed_job_id);
    bool areDependenciesSatisfied(const std::string& job_id) const;
    
    // Fault tolerance
    void enableRetryPolicy(size_t max_retries, std::chrono::milliseconds retry_delay);
    void disableRetryPolicy();

private:
    // Thread-safe job queue with priority
    struct JobQueueItem {
        std::unique_ptr<Job> job;
        std::chrono::system_clock::time_point submit_time;
        size_t retry_count = 0;
        
        JobQueueItem(std::unique_ptr<Job> j) : job(std::move(j)), submit_time(std::chrono::system_clock::now()) {}
    };
    
    // Scheduling algorithms
    std::unique_ptr<Job> selectNextJob_FCFS();
    std::unique_ptr<Job> selectNextJob_Priority();
    std::unique_ptr<Job> selectNextJob_RoundRobin();
    std::unique_ptr<Job> selectNextJob_SJF();
    std::unique_ptr<Job> selectNextJob();
    
    // Worker thread management
    void workerThreadFunction();
    void schedulerThreadFunction();
    void cleanupCompletedJobs();
    
    // Job execution
    void executeJob(std::unique_ptr<Job> job);
    void handleJobCompletion(const std::string& job_id, bool success);
    void handleJobFailure(std::unique_ptr<Job> job, const std::string& error);
    
    // Internal state
    std::atomic<bool> running_;
    std::atomic<bool> paused_;
    SchedulingAlgorithm algorithm_;
    size_t max_workers_;
    std::atomic<size_t> current_workers_;
    
    // Thread management
    std::vector<std::thread> worker_threads_;
    std::thread scheduler_thread_;
    
    // Job storage and queues
    std::queue<JobQueueItem> job_queue_;
    std::unordered_map<std::string, JobStatus> job_statuses_;
    std::unordered_map<std::string, std::unique_ptr<Job>> completed_jobs_;
    std::unordered_map<std::string, std::vector<std::string>> job_dependencies_;
    std::unordered_map<std::string, std::vector<std::string>> reverse_dependencies_;
    
    // Resource management
    std::shared_ptr<ResourceManager> resource_manager_;
    
    // Synchronization
    mutable std::mutex queue_mutex_;
    mutable std::mutex status_mutex_;
    mutable std::mutex metrics_mutex_;
    std::condition_variable queue_cv_;
    std::condition_variable worker_cv_;
    
    // Metrics
    std::atomic<size_t> total_jobs_submitted_;
    std::atomic<size_t> total_jobs_completed_;
    std::atomic<size_t> total_jobs_failed_;
    std::atomic<double> total_wait_time_ms_;
    double total_execution_time_ms_;
    std::chrono::system_clock::time_point scheduler_start_time_;
    
    // Retry policy
    bool retry_enabled_;
    size_t max_retries_;
    std::chrono::milliseconds retry_delay_;
    
    // Round robin state
    size_t round_robin_index_;
    std::vector<std::string> round_robin_queue_;
};

} // namespace job_scheduler
