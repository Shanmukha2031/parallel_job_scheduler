#include "cli.h"
#include <iostream>
#include <sstream>
#include <thread>
#include <chrono>
#include <random>
#include <iomanip>

namespace job_scheduler {

SchedulerCLI::SchedulerCLI() : prompt_("scheduler> "), running_(false) {
    registerCommands();
}

SchedulerCLI::SchedulerCLI(std::shared_ptr<JobScheduler> scheduler)
    : scheduler_(scheduler), prompt_("scheduler> "), running_(false) {
    registerCommands();
}

void SchedulerCLI::run() {
    printWelcome();
    runInteractive();
}

void SchedulerCLI::runInteractive() {
    running_ = true;
    std::string line;
    
    while (running_ && std::getline(std::cin, line)) {
        if (line.empty()) {
            std::cout << prompt_;
            continue;
        }
        
        if (line == "quit" || line == "exit") {
            break;
        }
        
        executeCommand(line);
        std::cout << prompt_;
    }
    
    running_ = false;
}

void SchedulerCLI::executeCommand(const std::string& command_line) {
    auto args = parseCommandLine(command_line);
    if (args.empty()) {
        return;
    }
    
    const std::string& command = args[0];
    
    for (const auto& cmd : commands_) {
        if (cmd.name == command) {
            try {
                cmd.handler(args);
            } catch (const std::exception& e) {
                std::cout << "Error executing command: " << e.what() << std::endl;
            }
            return;
        }
    }
    
    std::cout << "Unknown command: " << command << ". Type 'help' for available commands." << std::endl;
}

void SchedulerCLI::registerCommands() {
    commands_ = {
        {"submit", "Submit a new job", [this](const std::vector<std::string>& args) { handleSubmit(args); }},
        {"status", "Get status of a job", [this](const std::vector<std::string>& args) { handleStatus(args); }},
        {"cancel", "Cancel a job", [this](const std::vector<std::string>& args) { handleCancel(args); }},
        {"list", "List jobs", [this](const std::vector<std::string>& args) { handleList(args); }},
        {"metrics", "Show metrics", [this](const std::vector<std::string>& args) { handleMetrics(args); }},
        {"start", "Start the scheduler", [this](const std::vector<std::string>& args) { handleStart(args); }},
        {"stop", "Stop the scheduler", [this](const std::vector<std::string>& args) { handleStop(args); }},
        {"pause", "Pause the scheduler", [this](const std::vector<std::string>& args) { handlePause(args); }},
        {"resume", "Resume the scheduler", [this](const std::vector<std::string>& args) { handleResume(args); }},
        {"config", "Configure scheduler", [this](const std::vector<std::string>& args) { handleConfig(args); }},
        {"help", "Show help", [this](const std::vector<std::string>& args) { handleHelp(args); }},
        {"quit", "Quit the CLI", [this](const std::vector<std::string>& args) { handleQuit(args); }},
        {"exit", "Exit the CLI", [this](const std::vector<std::string>& args) { handleQuit(args); }}
    };
}

std::vector<std::string> SchedulerCLI::parseCommandLine(const std::string& line) {
    std::vector<std::string> args;
    std::stringstream ss(line);
    std::string arg;
    
    while (ss >> arg) {
        args.push_back(arg);
    }
    
    return args;
}

void SchedulerCLI::handleSubmit(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    if (args.size() < 2) {
        std::cout << "Usage: submit <job_id> [type] [duration_ms]" << std::endl;
        std::cout << "Types: cpu, memory, network, file, fail" << std::endl;
        return;
    }
    
    const std::string& job_id = args[1];
    std::string type = args.size() > 2 ? args[2] : "cpu";
    size_t duration = args.size() > 3 ? std::stoul(args[3]) : 1000;
    
    JobPriority priority = JobPriority::NORMAL;
    std::function<void()> job_func;
    
    if (type == "cpu") {
        job_func = createCPUIntensiveJob(job_id, duration);
    } else if (type == "memory") {
        job_func = createMemoryIntensiveJob(job_id, duration / 10); // Convert to MB
    } else if (type == "network") {
        job_func = createSampleJob(job_id, duration);
    } else if (type == "file") {
        job_func = createSampleJob(job_id, duration);
    } else if (type == "fail") {
        job_func = createFailingJob(job_id, duration);
        priority = JobPriority::HIGH; // Higher priority for failing jobs to test error handling
    } else {
        job_func = createSampleJob(job_id, duration);
    }
    
    std::string submitted_id = scheduler_->submitJob(job_id, priority, job_func);
    if (!submitted_id.empty()) {
        std::cout << "Job '" << submitted_id << "' submitted successfully." << std::endl;
    } else {
        std::cout << "Failed to submit job." << std::endl;
    }
}

void SchedulerCLI::handleStatus(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    if (args.size() < 2) {
        std::cout << "Usage: status <job_id>" << std::endl;
        return;
    }
    
    const std::string& job_id = args[1];
    printJobStatus(job_id);
}

void SchedulerCLI::handleCancel(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    if (args.size() < 2) {
        std::cout << "Usage: cancel <job_id>" << std::endl;
        return;
    }
    
    const std::string& job_id = args[1];
    if (scheduler_->cancelJob(job_id)) {
        std::cout << "Job '" << job_id << "' cancelled successfully." << std::endl;
    } else {
        std::cout << "Failed to cancel job '" << job_id << "' (job not found or already completed)." << std::endl;
    }
}

void SchedulerCLI::handleList(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    std::string filter = args.size() > 1 ? args[1] : "all";
    
    if (filter == "pending" || filter == "all") {
        auto pending = scheduler_->getPendingJobs();
        if (!pending.empty()) {
            std::cout << "Pending jobs (" << pending.size() << "): ";
            for (const auto& job_id : pending) {
                std::cout << job_id << " ";
            }
            std::cout << std::endl;
        }
    }
    
    if (filter == "running" || filter == "all") {
        auto running = scheduler_->getRunningJobs();
        if (!running.empty()) {
            std::cout << "Running jobs (" << running.size() << "): ";
            for (const auto& job_id : running) {
                std::cout << job_id << " ";
            }
            std::cout << std::endl;
        } else {
            std::cout << "No jobs currently running." << std::endl;
        }
    }
    
    if (filter == "failed" || filter == "all") {
        auto failed = scheduler_->getFailedJobs();
        if (!failed.empty()) {
            std::cout << "Failed jobs (" << failed.size() << "): ";
            for (const auto& job_id : failed) {
                std::cout << job_id << " ";
            }
            std::cout << std::endl;
        }
    }
    
    std::cout << "Queue size: " << scheduler_->getQueueSize() << std::endl;
    std::cout << "Running jobs: " << scheduler_->getRunningJobsCount() << std::endl;
}

void SchedulerCLI::handleMetrics(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    printMetrics();
}

void SchedulerCLI::handleStart(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    scheduler_->start();
    std::cout << "Scheduler started." << std::endl;
}

void SchedulerCLI::handleStop(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    scheduler_->stop();
    std::cout << "Scheduler stopped." << std::endl;
}

void SchedulerCLI::handlePause(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    scheduler_->pause();
    std::cout << "Scheduler paused." << std::endl;
}

void SchedulerCLI::handleResume(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    scheduler_->resume();
    std::cout << "Scheduler resumed." << std::endl;
}

void SchedulerCLI::handleConfig(const std::vector<std::string>& args) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    if (args.size() < 2) {
        std::cout << "Usage: config <parameter> [value]" << std::endl;
        std::cout << "Parameters: workers, algorithm" << std::endl;
        return;
    }
    
    const std::string& param = args[1];
    
    if (param == "workers") {
        if (args.size() > 2) {
            size_t workers = std::stoul(args[2]);
            scheduler_->setMaxWorkers(workers);
            std::cout << "Max workers set to " << workers << std::endl;
        } else {
            std::cout << "Current max workers: " << scheduler_->getRunningJobsCount() << std::endl;
        }
    } else if (param == "algorithm") {
        if (args.size() > 2) {
            std::string alg = args[2];
            if (alg == "fcfs") {
                scheduler_->setSchedulingAlgorithm(SchedulingAlgorithm::FIRST_COME_FIRST_SERVE);
                std::cout << "Algorithm set to First Come First Serve" << std::endl;
            } else if (alg == "priority") {
                scheduler_->setSchedulingAlgorithm(SchedulingAlgorithm::PRIORITY);
                std::cout << "Algorithm set to Priority" << std::endl;
            } else if (alg == "roundrobin") {
                scheduler_->setSchedulingAlgorithm(SchedulingAlgorithm::ROUND_ROBIN);
                std::cout << "Algorithm set to Round Robin" << std::endl;
            } else if (alg == "sjf") {
                scheduler_->setSchedulingAlgorithm(SchedulingAlgorithm::SHORTEST_JOB_FIRST);
                std::cout << "Algorithm set to Shortest Job First" << std::endl;
            } else {
                std::cout << "Unknown algorithm. Available: fcfs, priority, roundrobin, sjf" << std::endl;
            }
        } else {
            std::cout << "Current algorithm: " << static_cast<int>(scheduler_->getMetrics().queue_size) << std::endl;
        }
    } else {
        std::cout << "Unknown parameter: " << param << std::endl;
    }
}

void SchedulerCLI::handleHelp(const std::vector<std::string>& args) {
    printHelp();
}

void SchedulerCLI::handleQuit(const std::vector<std::string>& args) {
    running_ = false;
    if (scheduler_) {
        scheduler_->stop();
    }
    std::cout << "Goodbye!" << std::endl;
}

void SchedulerCLI::setScheduler(std::shared_ptr<JobScheduler> scheduler) {
    scheduler_ = scheduler;
}

void SchedulerCLI::setPrompt(const std::string& prompt) {
    prompt_ = prompt;
}

void SchedulerCLI::printWelcome() {
    std::cout << "================================================" << std::endl;
    std::cout << "    Parallel Job Scheduler CLI" << std::endl;
    std::cout << "================================================" << std::endl;
    std::cout << "Type 'help' for available commands." << std::endl;
    std::cout << "Type 'quit' or 'exit' to leave." << std::endl;
    std::cout << std::endl;
}

void SchedulerCLI::printHelp() {
    std::cout << "Available commands:" << std::endl;
    std::cout << "  submit <job_id> [type] [duration_ms]  - Submit a new job" << std::endl;
    std::cout << "  status <job_id>                       - Get job status" << std::endl;
    std::cout << "  cancel <job_id>                       - Cancel a job" << std::endl;
    std::cout << "  list [pending|running|failed|all]    - List jobs" << std::endl;
    std::cout << "  metrics                               - Show scheduler metrics" << std::endl;
    std::cout << "  start                                 - Start the scheduler" << std::endl;
    std::cout << "  stop                                  - Stop the scheduler" << std::endl;
    std::cout << "  pause                                 - Pause the scheduler" << std::endl;
    std::cout << "  resume                                - Resume the scheduler" << std::endl;
    std::cout << "  config <param> [value]                - Configure scheduler" << std::endl;
    std::cout << "  help                                  - Show this help" << std::endl;
    std::cout << "  quit/exit                             - Exit the CLI" << std::endl;
    std::cout << std::endl;
    std::cout << "Job types: cpu, memory, network, file, fail" << std::endl;
    std::cout << "Config parameters: workers, algorithm" << std::endl;
    std::cout << "Algorithms: fcfs, priority, roundrobin, sjf" << std::endl;
}

void SchedulerCLI::printJobStatus(const std::string& job_id) {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    JobStatus status = scheduler_->getJobStatus(job_id);
    std::string status_str;
    
    switch (status) {
        case JobStatus::PENDING: status_str = "PENDING"; break;
        case JobStatus::READY: status_str = "READY"; break;
        case JobStatus::RUNNING: status_str = "RUNNING"; break;
        case JobStatus::COMPLETED: status_str = "COMPLETED"; break;
        case JobStatus::FAILED: status_str = "FAILED"; break;
        case JobStatus::CANCELLED: status_str = "CANCELLED"; break;
        default: status_str = "UNKNOWN"; break;
    }
    
    std::cout << "Job '" << job_id << "' status: " << status_str << std::endl;
}

void SchedulerCLI::printMetrics() {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    auto metrics = scheduler_->getMetrics();
    
    std::cout << "=== Scheduler Metrics ===" << std::endl;
    std::cout << "Total jobs submitted: " << metrics.total_jobs_submitted << std::endl;
    std::cout << "Total jobs completed: " << metrics.total_jobs_completed << std::endl;
    std::cout << "Total jobs failed: " << metrics.total_jobs_failed << std::endl;
    std::cout << "Queue size: " << metrics.queue_size << std::endl;
    std::cout << "Running jobs: " << metrics.running_jobs << std::endl;
    std::cout << "Average wait time: " << std::fixed << std::setprecision(2) << metrics.average_wait_time_ms << " ms" << std::endl;
    std::cout << "Average execution time: " << std::fixed << std::setprecision(2) << metrics.average_execution_time_ms << " ms" << std::endl;
    std::cout << "Throughput: " << std::fixed << std::setprecision(2) << metrics.throughput_jobs_per_second << " jobs/sec" << std::endl;
    std::cout << "Resource utilization: " << std::fixed << std::setprecision(1) << (metrics.resource_utilization * 100) << "%" << std::endl;
    std::cout << "Scheduler running: " << (scheduler_->isRunning() ? "Yes" : "No") << std::endl;
}

void SchedulerCLI::printSystemStatus() {
    if (!scheduler_) {
        std::cout << "Error: No scheduler instance available." << std::endl;
        return;
    }
    
    std::cout << "=== System Status ===" << std::endl;
    std::cout << "Scheduler running: " << (scheduler_->isRunning() ? "Yes" : "No") << std::endl;
    std::cout << "Queue size: " << scheduler_->getQueueSize() << std::endl;
    std::cout << "Active workers: " << scheduler_->getRunningJobsCount() << std::endl;
}

std::function<void()> SchedulerCLI::createSampleJob(const std::string& job_id, size_t duration_ms) {
    return [job_id, duration_ms]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(duration_ms));
    };
}

std::function<void()> SchedulerCLI::createCPUIntensiveJob(const std::string& job_id, size_t iterations) {
    return [job_id, iterations]() {
        examples::cpuIntensiveTask(iterations);
    };
}

std::function<void()> SchedulerCLI::createMemoryIntensiveJob(const std::string& job_id, size_t size_mb) {
    return [job_id, size_mb]() {
        examples::memoryIntensiveTask(size_mb);
    };
}

std::function<void()> SchedulerCLI::createFailingJob(const std::string& job_id, size_t fail_after_ms) {
    return [job_id, fail_after_ms]() {
        examples::failingTask(fail_after_ms);
    };
}

std::string SchedulerCLI::getCurrentTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
    ss << "." << std::setfill('0') << std::setw(3) << ms.count();
    
    return ss.str();
}

// Example job implementations
namespace examples {

void cpuIntensiveTask(size_t iterations) {
    volatile double result = 0.0;
    for (size_t i = 0; i < iterations; ++i) {
        result += std::sin(i) * std::cos(i);
    }
}

void memoryIntensiveTask(size_t size_mb) {
    std::vector<char> data(size_mb * 1024 * 1024, 'x');
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    // Data goes out of scope and is automatically freed
}

void networkSimulationTask(size_t delay_ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
}

void fileProcessingTask(const std::string& filename) {
    // Simulate file processing
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
}

void failingTask(size_t fail_after_ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(fail_after_ms));
    throw std::runtime_error("Simulated job failure after " + std::to_string(fail_after_ms) + "ms");
}

} // namespace examples

} // namespace job_scheduler
