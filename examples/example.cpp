#include "scheduler.h"
#include "metrics.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <vector>

using namespace job_scheduler;

int main() {
    std::cout << "=== Parallel Job Scheduler Example ===" << std::endl;
    
    // Initialize logging and metrics
    initializeLogging("example.log");
    initializeMetrics();
    
    // Create scheduler with 4 worker threads
    auto scheduler = std::make_unique<JobScheduler>(4);
    
    // Set scheduling algorithm to Priority
    scheduler->setSchedulingAlgorithm(SchedulingAlgorithm::PRIORITY);
    
    // Enable retry policy
    scheduler->enableRetryPolicy(2, std::chrono::milliseconds(500));
    
    // Start the scheduler
    scheduler->start();
    
    std::cout << "Scheduler started with 4 workers and priority scheduling." << std::endl;
    
    // Submit some sample jobs with different priorities
    std::vector<std::string> job_ids;
    
    // High priority CPU-intensive job
    job_ids.push_back(scheduler->submitJob("cpu_high", JobPriority::HIGH, []() {
        std::cout << "[CPU_HIGH] Starting CPU-intensive task..." << std::endl;
        volatile double result = 0.0;
        for (size_t i = 0; i < 1000000; ++i) {
            result += std::sin(i) * std::cos(i);
        }
        std::cout << "[CPU_HIGH] CPU-intensive task completed." << std::endl;
    }));
    
    // Normal priority memory-intensive job
    job_ids.push_back(scheduler->submitJob("memory_normal", JobPriority::NORMAL, []() {
        std::cout << "[MEMORY_NORMAL] Starting memory-intensive task..." << std::endl;
        std::vector<char> data(10 * 1024 * 1024, 'x'); // 10MB
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        std::cout << "[MEMORY_NORMAL] Memory-intensive task completed." << std::endl;
    }));
    
    // Low priority network simulation job
    job_ids.push_back(scheduler->submitJob("network_low", JobPriority::LOW, []() {
        std::cout << "[NETWORK_LOW] Starting network simulation..." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        std::cout << "[NETWORK_LOW] Network simulation completed." << std::endl;
    }));
    
    // Critical priority file processing job
    job_ids.push_back(scheduler->submitJob("file_critical", JobPriority::CRITICAL, []() {
        std::cout << "[FILE_CRITICAL] Starting file processing..." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        std::cout << "[FILE_CRITICAL] File processing completed." << std::endl;
    }));
    
    // Job that will fail (to test error handling)
    job_ids.push_back(scheduler->submitJob("failing_job", JobPriority::NORMAL, []() {
        std::cout << "[FAILING] Starting job that will fail..." << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        throw std::runtime_error("Simulated job failure");
    }));
    
    std::cout << "Submitted " << job_ids.size() << " jobs." << std::endl;
    
    // Monitor job execution
    bool all_completed = false;
    int check_count = 0;
    const int max_checks = 50; // 5 seconds max
    
    while (!all_completed && check_count < max_checks) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        all_completed = true;
        for (const auto& job_id : job_ids) {
            JobStatus status = scheduler->getJobStatus(job_id);
            if (status != JobStatus::COMPLETED && status != JobStatus::FAILED && status != JobStatus::CANCELLED) {
                all_completed = false;
                break;
            }
        }
        
        check_count++;
        
        // Print metrics every 10 checks (1 second)
        if (check_count % 10 == 0) {
            auto metrics = scheduler->getMetrics();
            std::cout << "Metrics: Queue=" << metrics.queue_size 
                      << ", Running=" << metrics.running_jobs
                      << ", Completed=" << metrics.total_jobs_completed
                      << ", Failed=" << metrics.total_jobs_failed << std::endl;
        }
    }
    
    // Print final results
    std::cout << "\n=== Final Results ===" << std::endl;
    for (const auto& job_id : job_ids) {
        JobStatus status = scheduler->getJobStatus(job_id);
        std::string status_str;
        switch (status) {
            case JobStatus::COMPLETED: status_str = "COMPLETED"; break;
            case JobStatus::FAILED: status_str = "FAILED"; break;
            case JobStatus::CANCELLED: status_str = "CANCELLED"; break;
            default: status_str = "UNKNOWN"; break;
        }
        std::cout << "Job '" << job_id << "': " << status_str << std::endl;
    }
    
    // Print final metrics
    auto final_metrics = scheduler->getMetrics();
    std::cout << "\n=== Final Metrics ===" << std::endl;
    std::cout << "Total jobs submitted: " << final_metrics.total_jobs_submitted << std::endl;
    std::cout << "Total jobs completed: " << final_metrics.total_jobs_completed << std::endl;
    std::cout << "Total jobs failed: " << final_metrics.total_jobs_failed << std::endl;
    std::cout << "Average wait time: " << std::fixed << std::setprecision(2) 
              << final_metrics.average_wait_time_ms << " ms" << std::endl;
    std::cout << "Average execution time: " << std::fixed << std::setprecision(2) 
              << final_metrics.average_execution_time_ms << " ms" << std::endl;
    std::cout << "Throughput: " << std::fixed << std::setprecision(2) 
              << final_metrics.throughput_jobs_per_second << " jobs/sec" << std::endl;
    
    // Export metrics to files
    if (g_metrics) {
        g_metrics->exportToJson("example_metrics.json");
        g_metrics->exportToCsv("example_metrics.csv");
        std::cout << "Metrics exported to example_metrics.json and example_metrics.csv" << std::endl;
    }
    
    // Stop the scheduler
    scheduler->stop();
    std::cout << "\nExample completed successfully!" << std::endl;
    
    return 0;
}
