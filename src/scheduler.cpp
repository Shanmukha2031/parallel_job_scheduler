#include "scheduler.h"
#include "metrics.h"
#include <algorithm>
#include <chrono>
#include <random>
#include <sstream>

namespace job_scheduler {

JobScheduler::JobScheduler()
    : running_(false), paused_(false), algorithm_(SchedulingAlgorithm::FIRST_COME_FIRST_SERVE),
      max_workers_(std::thread::hardware_concurrency()), current_workers_(0),
      total_jobs_submitted_(0), total_jobs_completed_(0), total_jobs_failed_(0),
      total_wait_time_ms_(0.0), total_execution_time_ms_(0.0),
      retry_enabled_(false), max_retries_(3), retry_delay_(std::chrono::milliseconds(1000)),
      round_robin_index_(0) {
    
    resource_manager_ = std::make_shared<ResourceManager>();
}

JobScheduler::JobScheduler(size_t max_workers)
    : running_(false), paused_(false), algorithm_(SchedulingAlgorithm::FIRST_COME_FIRST_SERVE),
      max_workers_(max_workers), current_workers_(0),
      total_jobs_submitted_(0), total_jobs_completed_(0), total_jobs_failed_(0),
      total_wait_time_ms_(0.0), total_execution_time_ms_(0.0),
      retry_enabled_(false), max_retries_(3), retry_delay_(std::chrono::milliseconds(1000)),
      round_robin_index_(0) {
    
    resource_manager_ = std::make_shared<ResourceManager>();
}

JobScheduler::JobScheduler(size_t max_workers, SchedulingAlgorithm algorithm)
    : running_(false), paused_(false), algorithm_(algorithm),
      max_workers_(max_workers), current_workers_(0),
      total_jobs_submitted_(0), total_jobs_completed_(0), total_jobs_failed_(0),
      total_wait_time_ms_(0.0), total_execution_time_ms_(0.0),
      retry_enabled_(false), max_retries_(3), retry_delay_(std::chrono::milliseconds(1000)),
      round_robin_index_(0) {
    
    resource_manager_ = std::make_shared<ResourceManager>();
}

JobScheduler::~JobScheduler() {
    stop();
}

void JobScheduler::start() {
    if (running_.load()) {
        return;
    }
    
    running_ = true;
    scheduler_start_time_ = std::chrono::system_clock::now();
    
    // Start worker threads
    for (size_t i = 0; i < max_workers_; ++i) {
        worker_threads_.emplace_back(&JobScheduler::workerThreadFunction, this);
    }
    
    // Start scheduler thread
    scheduler_thread_ = std::thread(&JobScheduler::schedulerThreadFunction, this);
    
    if (g_logger) {
        g_logger->info("Job scheduler started with " + std::to_string(max_workers_) + " workers");
    }
}

void JobScheduler::stop() {
    if (!running_.load()) {
        return;
    }
    
    running_ = false;
    queue_cv_.notify_all();
    worker_cv_.notify_all();
    
    // Wait for all worker threads to finish
    for (auto& thread : worker_threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    worker_threads_.clear();
    
    // Wait for scheduler thread to finish
    if (scheduler_thread_.joinable()) {
        scheduler_thread_.join();
    }
    
    current_workers_ = 0;
    
    if (g_logger) {
        g_logger->info("Job scheduler stopped");
    }
}

void JobScheduler::pause() {
    paused_ = true;
    if (g_logger) {
        g_logger->info("Job scheduler paused");
    }
}

void JobScheduler::resume() {
    paused_ = false;
    queue_cv_.notify_all();
    worker_cv_.notify_all();
    if (g_logger) {
        g_logger->info("Job scheduler resumed");
    }
}

bool JobScheduler::isRunning() const {
    return running_.load();
}

std::string JobScheduler::submitJob(std::unique_ptr<Job> job) {
    if (!job) {
        return "";
    }
    
    const std::string job_id = job->getId();
    
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        job_queue_.emplace(std::move(job));
    }
    
    {
        std::lock_guard<std::mutex> lock(status_mutex_);
        job_statuses_[job_id] = JobStatus::PENDING;
    }
    
    total_jobs_submitted_++;
    
    queue_cv_.notify_one();
    
    if (g_logger) {
        g_logger->logJobEvent(job_id, "SUBMITTED");
    }
    
    return job_id;
}

std::string JobScheduler::submitJob(const std::string& id, JobPriority priority, std::function<void()> func) {
    auto job = std::make_unique<Job>(id, priority);
    job->setExecutionFunction(func);
    return submitJob(std::move(job));
}

bool JobScheduler::cancelJob(const std::string& job_id) {
    std::lock_guard<std::mutex> lock(status_mutex_);
    
    auto it = job_statuses_.find(job_id);
    if (it != job_statuses_.end() && 
        (it->second == JobStatus::PENDING || it->second == JobStatus::READY)) {
        it->second = JobStatus::CANCELLED;
        
        if (g_logger) {
            g_logger->logJobEvent(job_id, "CANCELLED");
        }
        return true;
    }
    
    return false;
}

JobStatus JobScheduler::getJobStatus(const std::string& job_id) const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    
    auto it = job_statuses_.find(job_id);
    if (it != job_statuses_.end()) {
        return it->second;
    }
    
    return JobStatus::FAILED; // Job not found
}

void JobScheduler::setSchedulingAlgorithm(SchedulingAlgorithm algorithm) {
    algorithm_ = algorithm;
    if (g_logger) {
        g_logger->logSchedulerEvent("ALGORITHM_CHANGED", "New algorithm: " + std::to_string(static_cast<int>(algorithm)));
    }
}

void JobScheduler::setMaxWorkers(size_t max_workers) {
    max_workers_ = max_workers;
    if (g_logger) {
        g_logger->logSchedulerEvent("MAX_WORKERS_CHANGED", "New max workers: " + std::to_string(max_workers));
    }
}

void JobScheduler::setResourceManager(std::shared_ptr<ResourceManager> resource_manager) {
    resource_manager_ = resource_manager;
}

size_t JobScheduler::getQueueSize() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return job_queue_.size();
}

size_t JobScheduler::getRunningJobsCount() const {
    return current_workers_.load();
}

std::vector<std::string> JobScheduler::getRunningJobs() const {
    // This is a simplified implementation
    // In a real system, you'd maintain a list of currently running jobs
    return {};
}

std::vector<std::string> JobScheduler::getPendingJobs() const {
    std::vector<std::string> pending_jobs;
    std::lock_guard<std::mutex> lock(status_mutex_);
    
    for (const auto& pair : job_statuses_) {
        if (pair.second == JobStatus::PENDING || pair.second == JobStatus::READY) {
            pending_jobs.push_back(pair.first);
        }
    }
    
    return pending_jobs;
}

std::vector<std::string> JobScheduler::getFailedJobs() const {
    std::vector<std::string> failed_jobs;
    std::lock_guard<std::mutex> lock(status_mutex_);
    
    for (const auto& pair : job_statuses_) {
        if (pair.second == JobStatus::FAILED) {
            failed_jobs.push_back(pair.first);
        }
    }
    
    return failed_jobs;
}

JobScheduler::SchedulerMetrics JobScheduler::getMetrics() const {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    SchedulerMetrics metrics;
    metrics.total_jobs_submitted = total_jobs_submitted_.load();
    metrics.total_jobs_completed = total_jobs_completed_.load();
    metrics.total_jobs_failed = total_jobs_failed_.load();
    metrics.queue_size = getQueueSize();
    metrics.running_jobs = current_workers_.load();
    
    if (total_jobs_completed_.load() > 0) {
        metrics.average_wait_time_ms = total_wait_time_ms_.load() / total_jobs_completed_.load();
        metrics.average_execution_time_ms = total_execution_time_ms_ / total_jobs_completed_.load();
    }
    
    auto current_time = std::chrono::system_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - scheduler_start_time_).count();
    if (elapsed > 0) {
        metrics.throughput_jobs_per_second = static_cast<double>(total_jobs_completed_.load()) / elapsed;
    }
    
    if (resource_manager_) {
        metrics.resource_utilization = resource_manager_->getCpuUtilization();
    }
    
    return metrics;
}

void JobScheduler::resetMetrics() {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    total_jobs_submitted_ = 0;
    total_jobs_completed_ = 0;
    total_jobs_failed_ = 0;
    total_wait_time_ms_ = 0.0;
    total_execution_time_ms_ = 0.0;
    scheduler_start_time_ = std::chrono::system_clock::now();
}

void JobScheduler::resolveDependencies(const std::string& completed_job_id) {
    std::lock_guard<std::mutex> lock(status_mutex_);
    
    auto it = reverse_dependencies_.find(completed_job_id);
    if (it != reverse_dependencies_.end()) {
        for (const auto& dependent_job_id : it->second) {
            // Remove the completed job from dependencies
            auto dep_it = job_dependencies_.find(dependent_job_id);
            if (dep_it != job_dependencies_.end()) {
                dep_it->second.erase(
                    std::remove(dep_it->second.begin(), dep_it->second.end(), completed_job_id),
                    dep_it->second.end()
                );
                
                // If no more dependencies, mark as ready
                if (dep_it->second.empty()) {
                    auto status_it = job_statuses_.find(dependent_job_id);
                    if (status_it != job_statuses_.end() && status_it->second == JobStatus::PENDING) {
                        status_it->second = JobStatus::READY;
                    }
                }
            }
        }
    }
}

bool JobScheduler::areDependenciesSatisfied(const std::string& job_id) const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    
    auto it = job_dependencies_.find(job_id);
    if (it == job_dependencies_.end()) {
        return true; // No dependencies
    }
    
    for (const auto& dep_id : it->second) {
        auto status_it = job_statuses_.find(dep_id);
        if (status_it == job_statuses_.end() || status_it->second != JobStatus::COMPLETED) {
            return false;
        }
    }
    
    return true;
}

void JobScheduler::enableRetryPolicy(size_t max_retries, std::chrono::milliseconds retry_delay) {
    retry_enabled_ = true;
    max_retries_ = max_retries;
    retry_delay_ = retry_delay;
}

void JobScheduler::disableRetryPolicy() {
    retry_enabled_ = false;
}

std::unique_ptr<Job> JobScheduler::selectNextJob_FCFS() {
    if (job_queue_.empty()) {
        return nullptr;
    }
    
    auto job_item = std::move(const_cast<JobQueueItem&>(job_queue_.front()));
    job_queue_.pop();
    
    return std::move(job_item.job);
}

std::unique_ptr<Job> JobScheduler::selectNextJob_Priority() {
    if (job_queue_.empty()) {
        return nullptr;
    }
    
    // Find job with highest priority
    std::queue<JobQueueItem> temp_queue;
    std::unique_ptr<Job> selected_job = nullptr;
    JobPriority highest_priority = JobPriority::LOW;
    
    while (!job_queue_.empty()) {
        auto job_item = std::move(const_cast<JobQueueItem&>(job_queue_.front()));
        job_queue_.pop();
        
        if (job_item.job->getPriority() >= highest_priority) {
            if (selected_job) {
                temp_queue.emplace(std::move(selected_job));
            }
            selected_job = std::move(job_item.job);
            highest_priority = selected_job->getPriority();
        } else {
            temp_queue.push(std::move(job_item));
        }
    }
    
    // Restore remaining jobs
    job_queue_ = std::move(temp_queue);
    
    return selected_job;
}

std::unique_ptr<Job> JobScheduler::selectNextJob_RoundRobin() {
    if (job_queue_.empty()) {
        return nullptr;
    }
    
    // Simple round robin - just take from front
    auto job_item = std::move(const_cast<JobQueueItem&>(job_queue_.front()));
    job_queue_.pop();
    
    return std::move(job_item.job);
}

std::unique_ptr<Job> JobScheduler::selectNextJob_SJF() {
    if (job_queue_.empty()) {
        return nullptr;
    }
    
    // Find job with shortest estimated execution time
    std::queue<JobQueueItem> temp_queue;
    std::unique_ptr<Job> selected_job = nullptr;
    size_t shortest_time = std::numeric_limits<size_t>::max();
    
    while (!job_queue_.empty()) {
        auto job_item = std::move(const_cast<JobQueueItem&>(job_queue_.front()));
        job_queue_.pop();
        
        size_t exec_time = job_item.job->getResourceRequirements().max_execution_time_ms;
        if (exec_time < shortest_time) {
            if (selected_job) {
                temp_queue.emplace(std::move(selected_job));
            }
            selected_job = std::move(job_item.job);
            shortest_time = exec_time;
        } else {
            temp_queue.push(std::move(job_item));
        }
    }
    
    // Restore remaining jobs
    job_queue_ = std::move(temp_queue);
    
    return selected_job;
}

std::unique_ptr<Job> JobScheduler::selectNextJob() {
    switch (algorithm_) {
        case SchedulingAlgorithm::FIRST_COME_FIRST_SERVE:
            return selectNextJob_FCFS();
        case SchedulingAlgorithm::PRIORITY:
            return selectNextJob_Priority();
        case SchedulingAlgorithm::ROUND_ROBIN:
            return selectNextJob_RoundRobin();
        case SchedulingAlgorithm::SHORTEST_JOB_FIRST:
            return selectNextJob_SJF();
        default:
            return selectNextJob_FCFS();
    }
}

void JobScheduler::workerThreadFunction() {
    while (running_.load()) {
        std::unique_ptr<Job> job = nullptr;
        
        // Wait for a job or shutdown signal
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            queue_cv_.wait(lock, [this]() {
                return !job_queue_.empty() || !running_.load();
            });
            
            if (!running_.load()) {
                break;
            }
            
            if (!job_queue_.empty()) {
                job = selectNextJob();
            }
        }
        
        if (job) {
            executeJob(std::move(job));
        }
    }
}

void JobScheduler::schedulerThreadFunction() {
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        if (paused_.load()) {
            continue;
        }
        
        cleanupCompletedJobs();
    }
}

void JobScheduler::cleanupCompletedJobs() {
    // This could be extended to clean up old completed jobs periodically
    // For now, it's a placeholder
}

void JobScheduler::executeJob(std::unique_ptr<Job> job) {
    const std::string job_id = job->getId();
    
    // Check if job is cancelled
    {
        std::lock_guard<std::mutex> lock(status_mutex_);
        auto it = job_statuses_.find(job_id);
        if (it != job_statuses_.end() && it->second == JobStatus::CANCELLED) {
            return;
        }
    }
    
    // Allocate resources
    if (resource_manager_ && !resource_manager_->allocateResources(job->getResourceRequirements())) {
        // Resources not available, put job back in queue
        std::lock_guard<std::mutex> lock(queue_mutex_);
        job_queue_.emplace(std::move(job));
        return;
    }
    
    current_workers_++;
    
    try {
        if (g_logger) {
            g_logger->logJobEvent(job_id, "STARTED");
        }
        
        auto start_time = std::chrono::system_clock::now();
        job->execute();
        auto end_time = std::chrono::system_clock::now();
        
        auto execution_time = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        total_execution_time_ms_ += static_cast<double>(execution_time.count());
        
        // Deallocate resources
        if (resource_manager_) {
            resource_manager_->deallocateResources(job->getResourceRequirements());
        }
        
        handleJobCompletion(job_id, true);
        
        if (g_logger) {
            g_logger->logJobEvent(job_id, "COMPLETED", 
                "Execution time: " + std::to_string(execution_time.count()) + "ms");
        }
        
    } catch (const std::exception& e) {
        handleJobFailure(std::move(job), e.what());
    } catch (...) {
        handleJobFailure(std::move(job), "Unknown error");
    }
    
    current_workers_--;
    worker_cv_.notify_one();
}

void JobScheduler::handleJobCompletion(const std::string& job_id, bool success) {
    {
        std::lock_guard<std::mutex> lock(status_mutex_);
        auto it = job_statuses_.find(job_id);
        if (it != job_statuses_.end()) {
            it->second = success ? JobStatus::COMPLETED : JobStatus::FAILED;
        }
    }
    
    if (success) {
        total_jobs_completed_++;
        resolveDependencies(job_id);
    } else {
        total_jobs_failed_++;
    }
}

void JobScheduler::handleJobFailure(std::unique_ptr<Job> job, const std::string& error) {
    const std::string job_id = job->getId();
    
    // Deallocate resources
    if (resource_manager_) {
        resource_manager_->deallocateResources(job->getResourceRequirements());
    }
    
    if (g_logger) {
        g_logger->logJobEvent(job_id, "FAILED", error);
    }
    
    // Handle retry logic
    if (retry_enabled_) {
        // This would implement retry logic
        // For now, just mark as failed
    }
    
    handleJobCompletion(job_id, false);
}

} // namespace job_scheduler
