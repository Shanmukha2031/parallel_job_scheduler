#include "scheduler.h"
#include "cli.h"
#include "metrics.h"
#include <iostream>
#include <memory>
#include <signal.h>

namespace job_scheduler {

std::shared_ptr<JobScheduler> g_scheduler;

void signalHandler(int signal) {
    if (g_scheduler) {
        std::cout << "\nReceived signal " << signal << ". Shutting down scheduler..." << std::endl;
        g_scheduler->stop();
    }
    exit(0);
}

void setupSignalHandlers() {
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
}

} // namespace job_scheduler

int main(int argc, char* argv[]) {
    using namespace job_scheduler;
    
    std::cout << "Parallel Job Scheduler v1.0" << std::endl;
    std::cout << "==========================" << std::endl;
    
    // Initialize logging and metrics
    initializeLogging("scheduler.log");
    initializeMetrics();
    
    if (g_logger) {
        g_logger->info("Starting Parallel Job Scheduler");
    }
    
    // Setup signal handlers for graceful shutdown
    setupSignalHandlers();
    
    // Create scheduler with default configuration
    size_t max_workers = std::thread::hardware_concurrency();
    if (argc > 1) {
        try {
            max_workers = std::stoul(argv[1]);
        } catch (const std::exception& e) {
            std::cout << "Invalid worker count argument. Using default: " << max_workers << std::endl;
        }
    }
    
    g_scheduler = std::make_shared<JobScheduler>(max_workers);
    g_scheduler->start();
    
    std::cout << "Scheduler started with " << max_workers << " worker threads." << std::endl;
    
    // Create and run CLI
    auto cli = std::make_unique<SchedulerCLI>(g_scheduler);
    cli->run();
    
    // Cleanup
    if (g_scheduler) {
        g_scheduler->stop();
    }
    
    if (g_logger) {
        g_logger->info("Parallel Job Scheduler stopped");
    }
    
    return 0;
}
