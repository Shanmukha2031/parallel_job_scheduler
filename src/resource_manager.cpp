#include "resource_manager.h"
#include <thread>
#include <algorithm>

#ifdef __APPLE__
#include <sys/sysctl.h>
#include <mach/mach.h>
#elif __linux__
#include <unistd.h>
#include <sys/sysinfo.h>
#endif

namespace job_scheduler {

ResourceManager::ResourceManager() {
    detectSystemResources();
}

ResourceManager::ResourceManager(size_t total_cpu_cores, size_t total_memory_mb)
    : available_cpu_cores_(total_cpu_cores), available_memory_mb_(total_memory_mb),
      total_cpu_cores_(total_cpu_cores), total_memory_mb_(total_memory_mb) {
}

void ResourceManager::detectSystemResources() {
#ifdef __APPLE__
    // Get CPU core count
    int num_cpus;
    size_t size = sizeof(num_cpus);
    if (sysctlbyname("hw.ncpu", &num_cpus, &size, nullptr, 0) == 0) {
        total_cpu_cores_ = static_cast<size_t>(num_cpus);
    } else {
        total_cpu_cores_ = std::thread::hardware_concurrency();
    }
    
    // Get total memory
    int64_t total_memory;
    size_t mem_size = sizeof(total_memory);
    if (sysctlbyname("hw.memsize", &total_memory, &mem_size, nullptr, 0) == 0) {
        total_memory_mb_ = static_cast<size_t>(total_memory / (1024 * 1024));
    } else {
        total_memory_mb_ = 4096; // Default to 4GB
    }
    
#elif __linux__
    total_cpu_cores_ = std::thread::hardware_concurrency();
    
    struct sysinfo si;
    if (sysinfo(&si) == 0) {
        total_memory_mb_ = static_cast<size_t>(si.totalram / (1024 * 1024));
    } else {
        total_memory_mb_ = 4096; // Default to 4GB
    }
#else
    // Fallback for other systems
    total_cpu_cores_ = std::thread::hardware_concurrency();
    total_memory_mb_ = 4096; // Default to 4GB
#endif
    
    available_cpu_cores_ = total_cpu_cores_;
    available_memory_mb_ = total_memory_mb_;
}

bool ResourceManager::allocateResources(const ResourceRequirements& requirements) {
    std::unique_lock<std::mutex> lock(resource_mutex_);
    
    if (requirements.cpu_cores > available_cpu_cores_ ||
        requirements.memory_mb > available_memory_mb_) {
        return false;
    }
    
    available_cpu_cores_ -= requirements.cpu_cores;
    available_memory_mb_ -= requirements.memory_mb;
    
    return true;
}

void ResourceManager::deallocateResources(const ResourceRequirements& requirements) {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    
    available_cpu_cores_ += requirements.cpu_cores;
    available_memory_mb_ += requirements.memory_mb;
    
    // Notify waiting threads
    resource_cv_.notify_all();
}

bool ResourceManager::canAllocateResources(const ResourceRequirements& requirements) const {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    
    return requirements.cpu_cores <= available_cpu_cores_ &&
           requirements.memory_mb <= available_memory_mb_;
}

size_t ResourceManager::getAvailableCpuCores() const {
    return available_cpu_cores_.load();
}

size_t ResourceManager::getAvailableMemory() const {
    return available_memory_mb_.load();
}

size_t ResourceManager::getTotalCpuCores() const {
    return total_cpu_cores_;
}

size_t ResourceManager::getTotalMemory() const {
    return total_memory_mb_;
}

double ResourceManager::getCpuUtilization() const {
    return static_cast<double>(total_cpu_cores_ - available_cpu_cores_.load()) / total_cpu_cores_;
}

double ResourceManager::getMemoryUtilization() const {
    return static_cast<double>(total_memory_mb_ - available_memory_mb_.load()) / total_memory_mb_;
}

void ResourceManager::updateSystemResources() {
    // In a real implementation, this would query the system for current resource usage
    // For now, we'll just maintain our internal counters
    // This could be extended to monitor actual system resource usage
}

void ResourceManager::setResourceLimits(size_t cpu_cores, size_t memory_mb) {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    
    total_cpu_cores_ = cpu_cores;
    total_memory_mb_ = memory_mb;
    
    // Adjust available resources if the new limits are smaller
    if (available_cpu_cores_ > total_cpu_cores_) {
        available_cpu_cores_ = total_cpu_cores_;
    }
    if (available_memory_mb_ > total_memory_mb_) {
        available_memory_mb_ = total_memory_mb_;
    }
    
    resource_cv_.notify_all();
}

void ResourceManager::waitForResources(const ResourceRequirements& requirements) {
    std::unique_lock<std::mutex> lock(resource_mutex_);
    
    resource_cv_.wait(lock, [this, &requirements]() {
        return requirements.cpu_cores <= available_cpu_cores_ &&
               requirements.memory_mb <= available_memory_mb_;
    });
}

ResourceManager::ResourceMetrics ResourceManager::getMetrics() const {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    
    ResourceMetrics metrics;
    metrics.available_cpu_cores = available_cpu_cores_.load();
    metrics.available_memory_mb = available_memory_mb_.load();
    metrics.total_cpu_cores = total_cpu_cores_;
    metrics.total_memory_mb = total_memory_mb_;
    metrics.cpu_utilization = getCpuUtilization();
    metrics.memory_utilization = getMemoryUtilization();
    metrics.active_allocations = total_cpu_cores_ - available_cpu_cores_.load();
    
    return metrics;
}

} // namespace job_scheduler
