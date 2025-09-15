#pragma once

#include "scheduler.h"
#include <string>
#include <vector>
#include <memory>

namespace job_scheduler {

struct CLICommand {
    std::string name;
    std::string description;
    std::function<void(const std::vector<std::string>&)> handler;
};

class SchedulerCLI {
public:
    SchedulerCLI();
    explicit SchedulerCLI(std::shared_ptr<JobScheduler> scheduler);
    
    void run();
    void runInteractive();
    void executeCommand(const std::string& command_line);
    
    // Command handlers
    void handleSubmit(const std::vector<std::string>& args);
    void handleStatus(const std::vector<std::string>& args);
    void handleCancel(const std::vector<std::string>& args);
    void handleList(const std::vector<std::string>& args);
    void handleMetrics(const std::vector<std::string>& args);
    void handleStart(const std::vector<std::string>& args);
    void handleStop(const std::vector<std::string>& args);
    void handlePause(const std::vector<std::string>& args);
    void handleResume(const std::vector<std::string>& args);
    void handleConfig(const std::vector<std::string>& args);
    void handleHelp(const std::vector<std::string>& args);
    void handleQuit(const std::vector<std::string>& args);
    
    // Configuration
    void setScheduler(std::shared_ptr<JobScheduler> scheduler);
    void setPrompt(const std::string& prompt);
    
    // Utility methods
    void printWelcome();
    void printHelp();
    void printJobStatus(const std::string& job_id);
    void printMetrics();
    void printSystemStatus();

private:
    std::shared_ptr<JobScheduler> scheduler_;
    std::vector<CLICommand> commands_;
    std::string prompt_;
    bool running_;
    
    void registerCommands();
    std::vector<std::string> parseCommandLine(const std::string& line);
    std::string getCurrentTimestamp() const;
    
    // Job creation helpers
    std::function<void()> createSampleJob(const std::string& job_id, size_t duration_ms);
    std::function<void()> createCPUIntensiveJob(const std::string& job_id, size_t iterations);
    std::function<void()> createMemoryIntensiveJob(const std::string& job_id, size_t size_mb);
    std::function<void()> createFailingJob(const std::string& job_id, size_t fail_after_ms);
};

// Example job functions for demonstration
namespace examples {
    void cpuIntensiveTask(size_t iterations);
    void memoryIntensiveTask(size_t size_mb);
    void networkSimulationTask(size_t delay_ms);
    void fileProcessingTask(const std::string& filename);
    void failingTask(size_t fail_after_ms);
}

} // namespace job_scheduler
