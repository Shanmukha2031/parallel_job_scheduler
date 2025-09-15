#include <gtest/gtest.h>
#include "scheduler.h"
#include "metrics.h"
#include <thread>
#include <chrono>

using namespace job_scheduler;

class SchedulerTest : public ::testing::Test {
protected:
    void SetUp() override {
        initializeLogging("test_scheduler.log");
        initializeMetrics();
        scheduler_ = std::make_unique<JobScheduler>(2); // 2 workers for testing
    }
    
    void TearDown() override {
        if (scheduler_) {
            scheduler_->stop();
        }
    }
    
    std::unique_ptr<JobScheduler> scheduler_;
};

TEST_F(SchedulerTest, SchedulerCreation) {
    EXPECT_FALSE(scheduler_->isRunning());
    EXPECT_EQ(scheduler_->getQueueSize(), 0);
    EXPECT_EQ(scheduler_->getRunningJobsCount(), 0);
}

TEST_F(SchedulerTest, SchedulerStartStop) {
    scheduler_->start();
    EXPECT_TRUE(scheduler_->isRunning());
    
    scheduler_->stop();
    EXPECT_FALSE(scheduler_->isRunning());
}

TEST_F(SchedulerTest, JobSubmission) {
    scheduler_->start();
    
    std::string job_id = scheduler_->submitJob("test_job", JobPriority::NORMAL, []() {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    });
    
    EXPECT_FALSE(job_id.empty());
    EXPECT_EQ(job_id, "test_job");
    EXPECT_EQ(scheduler_->getQueueSize(), 1);
}

TEST_F(SchedulerTest, JobExecution) {
    scheduler_->start();
    
    bool executed = false;
    scheduler_->submitJob("test_job", JobPriority::NORMAL, [&executed]() {
        executed = true;
    });
    
    // Wait for job to be executed
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    EXPECT_TRUE(executed);
    EXPECT_EQ(scheduler_->getJobStatus("test_job"), JobStatus::COMPLETED);
}

TEST_F(SchedulerTest, JobCancellation) {
    scheduler_->start();
    
    scheduler_->submitJob("test_job", JobPriority::NORMAL, []() {
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    });
    
    // Cancel the job before it starts
    bool cancelled = scheduler_->cancelJob("test_job");
    EXPECT_TRUE(cancelled);
}

TEST_F(SchedulerTest, MultipleJobs) {
    scheduler_->start();
    
    const int num_jobs = 5;
    std::vector<bool> executed(num_jobs, false);
    
    for (int i = 0; i < num_jobs; ++i) {
        std::string job_id = "job_" + std::to_string(i);
        scheduler_->submitJob(job_id, JobPriority::NORMAL, [&executed, i]() {
            executed[i] = true;
        });
    }
    
    // Wait for all jobs to complete
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    for (int i = 0; i < num_jobs; ++i) {
        EXPECT_TRUE(executed[i]) << "Job " << i << " was not executed";
    }
}

TEST_F(SchedulerTest, PriorityScheduling) {
    scheduler_->setSchedulingAlgorithm(SchedulingAlgorithm::PRIORITY);
    scheduler_->start();
    
    std::vector<int> execution_order;
    
    // Submit jobs with different priorities
    scheduler_->submitJob("low_job", JobPriority::LOW, [&execution_order]() {
        execution_order.push_back(1);
    });
    
    scheduler_->submitJob("high_job", JobPriority::HIGH, [&execution_order]() {
        execution_order.push_back(2);
    });
    
    scheduler_->submitJob("normal_job", JobPriority::NORMAL, [&execution_order]() {
        execution_order.push_back(3);
    });
    
    // Wait for jobs to complete
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // High priority job should execute first
    EXPECT_EQ(execution_order[0], 2);
}

TEST_F(SchedulerTest, JobFailureHandling) {
    scheduler_->start();
    
    scheduler_->submitJob("failing_job", JobPriority::NORMAL, []() {
        throw std::runtime_error("Simulated failure");
    });
    
    // Wait for job to fail
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    EXPECT_EQ(scheduler_->getJobStatus("failing_job"), JobStatus::FAILED);
}

TEST_F(SchedulerTest, PauseResume) {
    scheduler_->start();
    
    bool executed = false;
    scheduler_->submitJob("test_job", JobPriority::NORMAL, [&executed]() {
        executed = true;
    });
    
    // Pause scheduler
    scheduler_->pause();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    
    // Job should not be executed yet
    EXPECT_FALSE(executed);
    
    // Resume scheduler
    scheduler_->resume();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // Job should now be executed
    EXPECT_TRUE(executed);
}

TEST_F(SchedulerTest, MetricsCollection) {
    scheduler_->start();
    
    scheduler_->submitJob("metric_job", JobPriority::NORMAL, []() {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    });
    
    // Wait for job to complete
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    auto metrics = scheduler_->getMetrics();
    EXPECT_GE(metrics.total_jobs_submitted, 1);
    EXPECT_GE(metrics.total_jobs_completed, 1);
}

TEST_F(SchedulerTest, RetryPolicy) {
    scheduler_->enableRetryPolicy(2, std::chrono::milliseconds(10));
    scheduler_->start();
    
    int execution_count = 0;
    scheduler_->submitJob("retry_job", JobPriority::NORMAL, [&execution_count]() {
        execution_count++;
        if (execution_count < 2) {
            throw std::runtime_error("Simulated failure for retry test");
        }
    });
    
    // Wait for job to complete (with retries)
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // Job should have been executed multiple times due to retries
    EXPECT_GE(execution_count, 2);
}
