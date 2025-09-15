#include "metrics.h"
#include <iomanip>
#include <sstream>
#include <fstream>
#include <algorithm>
#include <numeric>
#include <iostream>

namespace job_scheduler {

// Global instances
std::unique_ptr<Logger> g_logger;
std::unique_ptr<MetricsCollector> g_metrics;

void initializeLogging(const std::string& log_file) {
    g_logger = std::make_unique<Logger>(log_file);
}

void initializeMetrics() {
    g_metrics = std::make_unique<MetricsCollector>();
}

// MetricsCollector Implementation
MetricsCollector::MetricsCollector() : start_time_(std::chrono::system_clock::now()) {
}

MetricsCollector::~MetricsCollector() = default;

void MetricsCollector::recordJobSubmitted(const std::string& job_id, JobPriority priority) {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    JobMetrics metrics;
    metrics.job_id = job_id;
    metrics.priority = priority;
    metrics.submit_time = std::chrono::system_clock::now();
    metrics.success = false;
    
    job_metrics_.push_back(metrics);
}

void MetricsCollector::recordJobStarted(const std::string& job_id) {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    auto it = std::find_if(job_metrics_.begin(), job_metrics_.end(),
        [&job_id](const JobMetrics& metrics) { return metrics.job_id == job_id; });
    
    if (it != job_metrics_.end()) {
        it->start_time = std::chrono::system_clock::now();
        it->wait_time = std::chrono::duration_cast<std::chrono::milliseconds>(
            it->start_time - it->submit_time);
    }
}

void MetricsCollector::recordJobCompleted(const std::string& job_id, std::chrono::milliseconds execution_time) {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    auto it = std::find_if(job_metrics_.begin(), job_metrics_.end(),
        [&job_id](const JobMetrics& metrics) { return metrics.job_id == job_id; });
    
    if (it != job_metrics_.end()) {
        it->end_time = std::chrono::system_clock::now();
        it->execution_time = execution_time;
        it->success = true;
    }
}

void MetricsCollector::recordJobFailed(const std::string& job_id, const std::string& error) {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    auto it = std::find_if(job_metrics_.begin(), job_metrics_.end(),
        [&job_id](const JobMetrics& metrics) { return metrics.job_id == job_id; });
    
    if (it != job_metrics_.end()) {
        it->end_time = std::chrono::system_clock::now();
        it->execution_time = std::chrono::duration_cast<std::chrono::milliseconds>(
            it->end_time - it->start_time);
        it->success = false;
        it->error_message = error;
    }
}

void MetricsCollector::recordResourceUtilization(double cpu_util, double memory_util) {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    auto now = std::chrono::system_clock::now();
    resource_samples_.push_back(now);
    cpu_samples_.push_back(cpu_util);
    memory_samples_.push_back(memory_util);
    
    // Keep only last 1000 samples to prevent memory growth
    if (resource_samples_.size() > 1000) {
        resource_samples_.erase(resource_samples_.begin());
        cpu_samples_.erase(cpu_samples_.begin());
        memory_samples_.erase(memory_samples_.begin());
    }
}

void MetricsCollector::recordQueueSize(size_t size) {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    auto now = std::chrono::system_clock::now();
    queue_size_samples_.push_back(size);
    
    // Keep only last 1000 samples
    if (queue_size_samples_.size() > 1000) {
        queue_size_samples_.erase(queue_size_samples_.begin());
    }
}

void MetricsCollector::recordWorkerCount(size_t active, size_t total) {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    worker_samples_.push_back({active, total});
    
    // Keep only last 1000 samples
    if (worker_samples_.size() > 1000) {
        worker_samples_.erase(worker_samples_.begin());
    }
}

std::vector<MetricsCollector::JobMetrics> MetricsCollector::getJobMetrics() const {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    return job_metrics_;
}

MetricsCollector::SystemMetrics MetricsCollector::getSystemMetrics() const {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    SystemMetrics metrics;
    
    // Count jobs by status
    metrics.total_jobs_submitted = job_metrics_.size();
    metrics.total_jobs_completed = std::count_if(job_metrics_.begin(), job_metrics_.end(),
        [](const JobMetrics& m) { return m.success; });
    metrics.total_jobs_failed = metrics.total_jobs_submitted - metrics.total_jobs_completed;
    
    // Calculate averages
    if (!job_metrics_.empty()) {
        double total_wait = 0.0;
        double total_exec = 0.0;
        int completed_count = 0;
        
        for (const auto& job : job_metrics_) {
            if (job.start_time != std::chrono::system_clock::time_point{}) {
                total_wait += job.wait_time.count();
            }
            if (job.success) {
                total_exec += job.execution_time.count();
                completed_count++;
            }
        }
        
        if (completed_count > 0) {
            metrics.average_wait_time_ms = total_wait / job_metrics_.size();
            metrics.average_execution_time_ms = total_exec / completed_count;
        }
    }
    
    // Calculate throughput
    auto current_time = std::chrono::system_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time_).count();
    if (elapsed > 0) {
        metrics.throughput_jobs_per_second = static_cast<double>(metrics.total_jobs_completed) / elapsed;
    }
    
    // Resource utilization averages
    if (!cpu_samples_.empty()) {
        metrics.cpu_utilization = std::accumulate(cpu_samples_.begin(), cpu_samples_.end(), 0.0) / cpu_samples_.size();
    }
    if (!memory_samples_.empty()) {
        metrics.memory_utilization = std::accumulate(memory_samples_.begin(), memory_samples_.end(), 0.0) / memory_samples_.size();
    }
    
    // Current queue size
    metrics.current_queue_size = queue_size_samples_.empty() ? 0 : queue_size_samples_.back();
    
    // Current worker count
    metrics.active_workers = worker_samples_.empty() ? 0 : worker_samples_.back().first;
    
    return metrics;
}

std::vector<MetricsCollector::JobMetrics> MetricsCollector::getJobMetricsForTimeRange(
    std::chrono::system_clock::time_point start,
    std::chrono::system_clock::time_point end) const {
    
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    std::vector<JobMetrics> filtered_metrics;
    for (const auto& metrics : job_metrics_) {
        if (metrics.submit_time >= start && metrics.submit_time <= end) {
            filtered_metrics.push_back(metrics);
        }
    }
    
    return filtered_metrics;
}

void MetricsCollector::exportToJson(const std::string& filename) const {
    std::ofstream file(filename);
    if (!file.is_open()) {
        return;
    }
    
    auto metrics = getJobMetrics();
    auto system_metrics = getSystemMetrics();
    
    file << "{\n";
    file << "  \"system_metrics\": {\n";
    file << "    \"total_jobs_submitted\": " << system_metrics.total_jobs_submitted << ",\n";
    file << "    \"total_jobs_completed\": " << system_metrics.total_jobs_completed << ",\n";
    file << "    \"total_jobs_failed\": " << system_metrics.total_jobs_failed << ",\n";
    file << "    \"average_wait_time_ms\": " << system_metrics.average_wait_time_ms << ",\n";
    file << "    \"average_execution_time_ms\": " << system_metrics.average_execution_time_ms << ",\n";
    file << "    \"throughput_jobs_per_second\": " << system_metrics.throughput_jobs_per_second << ",\n";
    file << "    \"cpu_utilization\": " << system_metrics.cpu_utilization << ",\n";
    file << "    \"memory_utilization\": " << system_metrics.memory_utilization << ",\n";
    file << "    \"current_queue_size\": " << system_metrics.current_queue_size << ",\n";
    file << "    \"active_workers\": " << system_metrics.active_workers << "\n";
    file << "  },\n";
    file << "  \"job_metrics\": [\n";
    
    for (size_t i = 0; i < metrics.size(); ++i) {
        const auto& job = metrics[i];
        file << "    {\n";
        file << "      \"job_id\": \"" << job.job_id << "\",\n";
        file << "      \"priority\": " << static_cast<int>(job.priority) << ",\n";
        file << "      \"wait_time_ms\": " << job.wait_time.count() << ",\n";
        file << "      \"execution_time_ms\": " << job.execution_time.count() << ",\n";
        file << "      \"success\": " << (job.success ? "true" : "false");
        if (!job.error_message.empty()) {
            file << ",\n      \"error_message\": \"" << job.error_message << "\"";
        }
        file << "\n    }";
        if (i < metrics.size() - 1) {
            file << ",";
        }
        file << "\n";
    }
    
    file << "  ]\n";
    file << "}\n";
}

void MetricsCollector::exportToCsv(const std::string& filename) const {
    std::ofstream file(filename);
    if (!file.is_open()) {
        return;
    }
    
    auto metrics = getJobMetrics();
    
    // CSV header
    file << "job_id,priority,wait_time_ms,execution_time_ms,success,error_message\n";
    
    // CSV data
    for (const auto& job : metrics) {
        file << job.job_id << ",";
        file << static_cast<int>(job.priority) << ",";
        file << job.wait_time.count() << ",";
        file << job.execution_time.count() << ",";
        file << (job.success ? "true" : "false") << ",";
        file << "\"" << job.error_message << "\"\n";
    }
}

void MetricsCollector::clearMetrics() {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    
    job_metrics_.clear();
    resource_samples_.clear();
    cpu_samples_.clear();
    memory_samples_.clear();
    queue_size_samples_.clear();
    worker_samples_.clear();
    start_time_ = std::chrono::system_clock::now();
}

// Logger Implementation
Logger::Logger() : current_level_(LogLevel::INFO) {
}

Logger::Logger(const std::string& log_file) : current_level_(LogLevel::INFO), log_filename_(log_file) {
    setLogFile(log_file);
}

Logger::~Logger() {
    if (log_file_.is_open()) {
        log_file_.close();
    }
}

void Logger::setLogLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(log_mutex_);
    current_level_ = level;
}

void Logger::setLogFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(log_mutex_);
    
    if (log_file_.is_open()) {
        log_file_.close();
    }
    
    log_filename_ = filename;
    log_file_.open(filename, std::ios::app);
}

void Logger::log(LogLevel level, const std::string& message) {
    if (level < current_level_) {
        return;
    }
    
    writeLog(level, message);
}

void Logger::logJobEvent(const std::string& job_id, const std::string& event, const std::string& details) {
    std::string message = "[JOB:" + job_id + "] " + event;
    if (!details.empty()) {
        message += " - " + details;
    }
    log(LogLevel::INFO, message);
}

void Logger::logSchedulerEvent(const std::string& event, const std::string& details) {
    std::string message = "[SCHEDULER] " + event;
    if (!details.empty()) {
        message += " - " + details;
    }
    log(LogLevel::INFO, message);
}

void Logger::logError(const std::string& message, const std::string& details) {
    std::string full_message = message;
    if (!details.empty()) {
        full_message += " - " + details;
    }
    log(LogLevel::ERROR, full_message);
}

std::string Logger::getTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
    ss << "." << std::setfill('0') << std::setw(3) << ms.count();
    
    return ss.str();
}

std::string Logger::getLogLevelString(LogLevel level) const {
    switch (level) {
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO: return "INFO";
        case LogLevel::WARNING: return "WARNING";
        case LogLevel::ERROR: return "ERROR";
        case LogLevel::CRITICAL: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

void Logger::writeLog(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(log_mutex_);
    
    std::string log_entry = "[" + getTimestamp() + "] [" + getLogLevelString(level) + "] " + message + "\n";
    
    // Write to console
    std::cout << log_entry;
    
    // Write to file if open
    if (log_file_.is_open()) {
        log_file_ << log_entry;
        log_file_.flush();
    }
}

} // namespace job_scheduler
