#pragma once

#include <string>
#include <vector>
#include <chrono>
#include <memory>
#include <functional>
#include <mutex>

namespace job_scheduler {

enum class JobStatus {
    PENDING,
    READY,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED
};

enum class JobPriority {
    LOW = 1,
    NORMAL = 2,
    HIGH = 3,
    CRITICAL = 4
};

struct ResourceRequirements {
    size_t cpu_cores = 1;
    size_t memory_mb = 100;
    size_t max_execution_time_ms = 30000; // 30 seconds default
    
    ResourceRequirements() = default;
    ResourceRequirements(size_t cores, size_t memory, size_t time_ms)
        : cpu_cores(cores), memory_mb(memory), max_execution_time_ms(time_ms) {}
};

class Job {
public:
    Job(const std::string& id, JobPriority priority = JobPriority::NORMAL);
    Job(const std::string& id, JobPriority priority, const ResourceRequirements& resources);
    
    // Getters
    const std::string& getId() const { return id_; }
    JobStatus getStatus() const { return status_; }
    JobPriority getPriority() const { return priority_; }
    const ResourceRequirements& getResourceRequirements() const { return resource_requirements_; }
    const std::vector<std::string>& getDependencies() const { return dependencies_; }
    
    std::chrono::milliseconds getWaitTime() const;
    std::chrono::milliseconds getExecutionTime() const;
    std::chrono::system_clock::time_point getSubmitTime() const;
    std::chrono::system_clock::time_point getStartTime() const;
    std::chrono::system_clock::time_point getEndTime() const;
    
    // Setters
    void setStatus(JobStatus status);
    void addDependency(const std::string& job_id);
    void removeDependency(const std::string& job_id);
    void setExecutionFunction(std::function<void()> func);
    
    // Job execution
    void execute();
    bool isReady() const;
    bool hasDependencies() const;
    
    // Metrics
    void recordStart();
    void recordEnd();
    void recordFailure(const std::string& error_message);
    
    // Serialization
    std::string toJson() const;
    static std::unique_ptr<Job> fromJson(const std::string& json_str);

private:
    std::string id_;
    JobStatus status_;
    JobPriority priority_;
    ResourceRequirements resource_requirements_;
    std::vector<std::string> dependencies_;
    std::function<void()> execution_function_;
    
    std::chrono::system_clock::time_point submit_time_;
    std::chrono::system_clock::time_point start_time_;
    std::chrono::system_clock::time_point end_time_;
    std::string error_message_;
    
    mutable std::mutex status_mutex_;
};

} // namespace job_scheduler
