#pragma once

#include "job.h"
#include "scheduler.h"
#include <string>
#include <chrono>
#include <fstream>
#include <memory>

namespace job_scheduler {

enum class LogLevel {
    DEBUG,
    INFO,
    WARNING,
    ERROR,
    CRITICAL
};

class MetricsCollector {
public:
    MetricsCollector();
    ~MetricsCollector();
    
    // Job metrics
    void recordJobSubmitted(const std::string& job_id, JobPriority priority);
    void recordJobStarted(const std::string& job_id);
    void recordJobCompleted(const std::string& job_id, std::chrono::milliseconds execution_time);
    void recordJobFailed(const std::string& job_id, const std::string& error);
    
    // System metrics
    void recordResourceUtilization(double cpu_util, double memory_util);
    void recordQueueSize(size_t size);
    void recordWorkerCount(size_t active, size_t total);
    
    // Metrics queries
    struct JobMetrics {
        std::string job_id;
        JobPriority priority;
        std::chrono::system_clock::time_point submit_time;
        std::chrono::system_clock::time_point start_time;
        std::chrono::system_clock::time_point end_time;
        std::chrono::milliseconds wait_time;
        std::chrono::milliseconds execution_time;
        bool success;
        std::string error_message;
    };
    
    struct SystemMetrics {
        size_t total_jobs_submitted;
        size_t total_jobs_completed;
        size_t total_jobs_failed;
        double average_wait_time_ms;
        double average_execution_time_ms;
        double throughput_jobs_per_second;
        double cpu_utilization;
        double memory_utilization;
        size_t current_queue_size;
        size_t active_workers;
    };
    
    std::vector<JobMetrics> getJobMetrics() const;
    SystemMetrics getSystemMetrics() const;
    std::vector<JobMetrics> getJobMetricsForTimeRange(
        std::chrono::system_clock::time_point start,
        std::chrono::system_clock::time_point end) const;
    
    // Export functionality
    void exportToJson(const std::string& filename) const;
    void exportToCsv(const std::string& filename) const;
    void clearMetrics();

private:
    std::vector<JobMetrics> job_metrics_;
    std::vector<std::chrono::system_clock::time_point> resource_samples_;
    std::vector<double> cpu_samples_;
    std::vector<double> memory_samples_;
    std::vector<size_t> queue_size_samples_;
    std::vector<std::pair<size_t, size_t>> worker_samples_;
    
    mutable std::mutex metrics_mutex_;
    std::chrono::system_clock::time_point start_time_;
};

class Logger {
public:
    Logger();
    explicit Logger(const std::string& log_file);
    ~Logger();
    
    void setLogLevel(LogLevel level);
    void setLogFile(const std::string& filename);
    
    void log(LogLevel level, const std::string& message);
    void logJobEvent(const std::string& job_id, const std::string& event, const std::string& details = "");
    void logSchedulerEvent(const std::string& event, const std::string& details = "");
    void logError(const std::string& message, const std::string& details = "");
    
    // Convenience methods
    void debug(const std::string& message) { log(LogLevel::DEBUG, message); }
    void info(const std::string& message) { log(LogLevel::INFO, message); }
    void warning(const std::string& message) { log(LogLevel::WARNING, message); }
    void error(const std::string& message) { log(LogLevel::ERROR, message); }
    void critical(const std::string& message) { log(LogLevel::CRITICAL, message); }

private:
    LogLevel current_level_;
    std::ofstream log_file_;
    std::string log_filename_;
    mutable std::mutex log_mutex_;
    
    std::string getTimestamp() const;
    std::string getLogLevelString(LogLevel level) const;
    void writeLog(LogLevel level, const std::string& message);
};

// Global logger instance
extern std::unique_ptr<Logger> g_logger;
extern std::unique_ptr<MetricsCollector> g_metrics;

// Initialize global instances
void initializeLogging(const std::string& log_file = "scheduler.log");
void initializeMetrics();

} // namespace job_scheduler
