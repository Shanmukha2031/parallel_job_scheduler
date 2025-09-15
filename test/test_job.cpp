#include <gtest/gtest.h>
#include "job.h"
#include <thread>
#include <chrono>

using namespace job_scheduler;

class JobTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup code here
    }
    
    void TearDown() override {
        // Cleanup code here
    }
};

TEST_F(JobTest, JobCreation) {
    auto job = std::make_unique<Job>("test_job_1", JobPriority::HIGH);
    
    EXPECT_EQ(job->getId(), "test_job_1");
    EXPECT_EQ(job->getPriority(), JobPriority::HIGH);
    EXPECT_EQ(job->getStatus(), JobStatus::PENDING);
    EXPECT_TRUE(job->isReady());
    EXPECT_FALSE(job->hasDependencies());
}

TEST_F(JobTest, JobWithResources) {
    ResourceRequirements req(2, 512, 5000); // 2 cores, 512MB, 5 seconds
    auto job = std::make_unique<Job>("test_job_2", JobPriority::NORMAL, req);
    
    EXPECT_EQ(job->getId(), "test_job_2");
    EXPECT_EQ(job->getResourceRequirements().cpu_cores, 2);
    EXPECT_EQ(job->getResourceRequirements().memory_mb, 512);
    EXPECT_EQ(job->getResourceRequirements().max_execution_time_ms, 5000);
}

TEST_F(JobTest, JobDependencies) {
    auto job = std::make_unique<Job>("test_job_3", JobPriority::NORMAL);
    
    // Initially no dependencies
    EXPECT_FALSE(job->hasDependencies());
    EXPECT_TRUE(job->isReady());
    
    // Add a dependency
    job->addDependency("parent_job");
    EXPECT_TRUE(job->hasDependencies());
    EXPECT_FALSE(job->isReady());
    
    // Check dependency list
    auto deps = job->getDependencies();
    EXPECT_EQ(deps.size(), 1);
    EXPECT_EQ(deps[0], "parent_job");
    
    // Remove dependency
    job->removeDependency("parent_job");
    EXPECT_FALSE(job->hasDependencies());
    EXPECT_TRUE(job->isReady());
}

TEST_F(JobTest, JobExecution) {
    auto job = std::make_unique<Job>("test_job_4", JobPriority::NORMAL);
    
    bool executed = false;
    job->setExecutionFunction([&executed]() {
        executed = true;
    });
    
    // Execute the job
    job->execute();
    
    EXPECT_TRUE(executed);
    EXPECT_EQ(job->getStatus(), JobStatus::COMPLETED);
}

TEST_F(JobTest, JobExecutionFailure) {
    auto job = std::make_unique<Job>("test_job_5", JobPriority::NORMAL);
    
    job->setExecutionFunction([]() {
        throw std::runtime_error("Test failure");
    });
    
    // Execute the job
    job->execute();
    
    EXPECT_EQ(job->getStatus(), JobStatus::FAILED);
}

TEST_F(JobTest, JobTiming) {
    auto job = std::make_unique<Job>("test_job_6", JobPriority::NORMAL);
    
    auto submit_time = job->getSubmitTime();
    EXPECT_NE(submit_time, std::chrono::system_clock::time_point{});
    
    // Record start and end times
    job->recordStart();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    job->recordEnd();
    
    auto start_time = job->getStartTime();
    auto end_time = job->getEndTime();
    
    EXPECT_NE(start_time, std::chrono::system_clock::time_point{});
    EXPECT_NE(end_time, std::chrono::system_clock::time_point{});
    
    auto wait_time = job->getWaitTime();
    auto exec_time = job->getExecutionTime();
    
    EXPECT_GT(exec_time.count(), 5); // Should be at least 5ms
}

TEST_F(JobTest, JobJsonSerialization) {
    auto job = std::make_unique<Job>("test_job_7", JobPriority::HIGH);
    job->addDependency("dep1");
    job->addDependency("dep2");
    
    std::string json = job->toJson();
    EXPECT_FALSE(json.empty());
    EXPECT_NE(json.find("test_job_7"), std::string::npos);
    EXPECT_NE(json.find("dep1"), std::string::npos);
    EXPECT_NE(json.find("dep2"), std::string::npos);
}

TEST_F(JobTest, JobStatusChanges) {
    auto job = std::make_unique<Job>("test_job_8", JobPriority::NORMAL);
    
    EXPECT_EQ(job->getStatus(), JobStatus::PENDING);
    
    job->setStatus(JobStatus::RUNNING);
    EXPECT_EQ(job->getStatus(), JobStatus::RUNNING);
    
    job->setStatus(JobStatus::COMPLETED);
    EXPECT_EQ(job->getStatus(), JobStatus::COMPLETED);
}
