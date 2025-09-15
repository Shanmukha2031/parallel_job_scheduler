#include "job.h"
#include <chrono>
#include <sstream>
#include <iomanip>

namespace job_scheduler {

Job::Job(const std::string& id, JobPriority priority)
    : id_(id), status_(JobStatus::PENDING), priority_(priority), 
      submit_time_(std::chrono::system_clock::now()) {
}

Job::Job(const std::string& id, JobPriority priority, const ResourceRequirements& resources)
    : id_(id), status_(JobStatus::PENDING), priority_(priority), 
      resource_requirements_(resources), submit_time_(std::chrono::system_clock::now()) {
}

void Job::setStatus(JobStatus status) {
    std::lock_guard<std::mutex> lock(status_mutex_);
    status_ = status;
}

void Job::addDependency(const std::string& job_id) {
    std::lock_guard<std::mutex> lock(status_mutex_);
    if (std::find(dependencies_.begin(), dependencies_.end(), job_id) == dependencies_.end()) {
        dependencies_.push_back(job_id);
    }
}

void Job::removeDependency(const std::string& job_id) {
    std::lock_guard<std::mutex> lock(status_mutex_);
    dependencies_.erase(
        std::remove(dependencies_.begin(), dependencies_.end(), job_id),
        dependencies_.end()
    );
}

void Job::setExecutionFunction(std::function<void()> func) {
    execution_function_ = func;
}

void Job::execute() {
    recordStart();
    setStatus(JobStatus::RUNNING);
    
    try {
        if (execution_function_) {
            execution_function_();
        }
        recordEnd();
        setStatus(JobStatus::COMPLETED);
    } catch (const std::exception& e) {
        recordFailure(e.what());
        setStatus(JobStatus::FAILED);
    } catch (...) {
        recordFailure("Unknown error occurred during job execution");
        setStatus(JobStatus::FAILED);
    }
}

bool Job::isReady() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return status_ == JobStatus::PENDING && dependencies_.empty();
}

bool Job::hasDependencies() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return !dependencies_.empty();
}

void Job::recordStart() {
    start_time_ = std::chrono::system_clock::now();
}

void Job::recordEnd() {
    end_time_ = std::chrono::system_clock::now();
}

void Job::recordFailure(const std::string& error_message) {
    error_message_ = error_message;
    end_time_ = std::chrono::system_clock::now();
}

std::chrono::milliseconds Job::getWaitTime() const {
    if (start_time_ == std::chrono::system_clock::time_point{}) {
        return std::chrono::milliseconds(0);
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(start_time_ - submit_time_);
}

std::chrono::milliseconds Job::getExecutionTime() const {
    if (start_time_ == std::chrono::system_clock::time_point{} || 
        end_time_ == std::chrono::system_clock::time_point{}) {
        return std::chrono::milliseconds(0);
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(end_time_ - start_time_);
}

std::chrono::system_clock::time_point Job::getSubmitTime() const {
    return submit_time_;
}

std::chrono::system_clock::time_point Job::getStartTime() const {
    return start_time_;
}

std::chrono::system_clock::time_point Job::getEndTime() const {
    return end_time_;
}

std::string Job::toJson() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    
    std::stringstream ss;
    ss << "{\n";
    ss << "  \"id\": \"" << id_ << "\",\n";
    ss << "  \"status\": \"" << static_cast<int>(status_) << "\",\n";
    ss << "  \"priority\": \"" << static_cast<int>(priority_) << "\",\n";
    ss << "  \"resource_requirements\": {\n";
    ss << "    \"cpu_cores\": " << resource_requirements_.cpu_cores << ",\n";
    ss << "    \"memory_mb\": " << resource_requirements_.memory_mb << ",\n";
    ss << "    \"max_execution_time_ms\": " << resource_requirements_.max_execution_time_ms << "\n";
    ss << "  },\n";
    ss << "  \"dependencies\": [";
    for (size_t i = 0; i < dependencies_.size(); ++i) {
        ss << "\"" << dependencies_[i] << "\"";
        if (i < dependencies_.size() - 1) ss << ",";
    }
    ss << "],\n";
    
    // Convert time points to milliseconds since epoch
    auto submit_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        submit_time_.time_since_epoch()).count();
    ss << "  \"submit_time_ms\": " << submit_ms << ",\n";
    
    if (start_time_ != std::chrono::system_clock::time_point{}) {
        auto start_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            start_time_.time_since_epoch()).count();
        ss << "  \"start_time_ms\": " << start_ms << ",\n";
    }
    
    if (end_time_ != std::chrono::system_clock::time_point{}) {
        auto end_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            end_time_.time_since_epoch()).count();
        ss << "  \"end_time_ms\": " << end_ms << ",\n";
    }
    
    if (!error_message_.empty()) {
        ss << "  \"error_message\": \"" << error_message_ << "\",\n";
    }
    
    ss << "  \"wait_time_ms\": " << getWaitTime().count() << ",\n";
    ss << "  \"execution_time_ms\": " << getExecutionTime().count() << "\n";
    ss << "}";
    
    return ss.str();
}

std::unique_ptr<Job> Job::fromJson(const std::string& json_str) {
    // Simple JSON parsing - in a real implementation, you'd use a proper JSON library
    // This is a basic implementation for demonstration
    std::stringstream ss(json_str);
    std::string line;
    std::string id, priority_str, status_str;
    size_t cpu_cores = 1, memory_mb = 100, max_time = 30000;
    
    while (std::getline(ss, line)) {
        if (line.find("\"id\"") != std::string::npos) {
            size_t start = line.find("\"") + 1;
            size_t end = line.find("\"", start + 1);
            if (start != std::string::npos && end != std::string::npos) {
                id = line.substr(start + 1, end - start - 2);
            }
        }
        // Add more parsing logic as needed
    }
    
    if (id.empty()) {
        return nullptr;
    }
    
    auto job = std::make_unique<Job>(id, JobPriority::NORMAL);
    job->resource_requirements_ = ResourceRequirements(cpu_cores, memory_mb, max_time);
    return job;
}

} // namespace job_scheduler
