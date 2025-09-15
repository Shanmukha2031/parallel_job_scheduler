#pragma once

#include "job.h"
#include <map>
#include <mutex>
#include <atomic>
#include <condition_variable>

namespace job_scheduler {

class ResourceManager {
public:
    ResourceManager();
    explicit ResourceManager(size_t total_cpu_cores, size_t total_memory_mb);
    
    // Resource allocation
    bool allocateResources(const ResourceRequirements& requirements);
    void deallocateResources(const ResourceRequirements& requirements);
    bool canAllocateResources(const ResourceRequirements& requirements) const;
    
    // Resource queries
    size_t getAvailableCpuCores() const;
    size_t getAvailableMemory() const;
    size_t getTotalCpuCores() const;
    size_t getTotalMemory() const;
    double getCpuUtilization() const;
    double getMemoryUtilization() const;
    
    // Resource monitoring
    void updateSystemResources();
    void setResourceLimits(size_t cpu_cores, size_t memory_mb);
    
    // Thread-safe operations
    void waitForResources(const ResourceRequirements& requirements);
    
    // Metrics
    struct ResourceMetrics {
        size_t available_cpu_cores;
        size_t available_memory_mb;
        size_t total_cpu_cores;
        size_t total_memory_mb;
        double cpu_utilization;
        double memory_utilization;
        size_t active_allocations;
    };
    
    ResourceMetrics getMetrics() const;

private:
    std::atomic<size_t> available_cpu_cores_;
    std::atomic<size_t> available_memory_mb_;
    size_t total_cpu_cores_;
    size_t total_memory_mb_;
    
    mutable std::mutex resource_mutex_;
    std::condition_variable resource_cv_;
    
    void detectSystemResources();
};

} // namespace job_scheduler
