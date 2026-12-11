#include <gtest/gtest.h>

#include "core/db/DatabaseWorker.hpp"

#include <atomic>
#include <chrono>
#include <future>

TEST(database_worker, user_session_ready_barrier_and_epoch_cancel_queued_work)
{
    tb::db::DatabaseWorker worker;
    worker.Start();

    std::promise<bool> readyPromise;
    auto ready = readyPromise.get_future();
    worker.InitializeUserSession(":memory:", "", [&readyPromise](bool initialized) {
        readyPromise.set_value(initialized);
    });
    ASSERT_EQ(ready.wait_for(std::chrono::seconds(10)), std::future_status::ready);
    ASSERT_TRUE(ready.get());

    std::promise<void> taskStartedPromise;
    auto taskStarted = taskStartedPromise.get_future();
    std::promise<void> releaseTaskPromise;
    auto releaseTask = releaseTaskPromise.get_future().share();
    ASSERT_TRUE(worker.PostUserTask([&taskStartedPromise, releaseTask](const tb::db::UserSession&) {
        taskStartedPromise.set_value();
        releaseTask.wait();
    }));
    if (taskStarted.wait_for(std::chrono::seconds(10)) != std::future_status::ready)
    {
        releaseTaskPromise.set_value();
        worker.Stop();
        FAIL() << "User task did not start.";
        return;
    }

    std::atomic_bool staleTaskRan{ false };
    const bool staleTaskQueued = worker.PostUserTask([&staleTaskRan](const tb::db::UserSession&) {
        staleTaskRan.store(true);
    });
    if (!staleTaskQueued)
    {
        releaseTaskPromise.set_value();
        worker.Stop();
        FAIL() << "Could not queue stale user task.";
        return;
    }

    std::promise<void> closedPromise;
    auto closed = closedPromise.get_future();
    worker.CloseUserSession([&closedPromise]() {
        closedPromise.set_value();
    });
    releaseTaskPromise.set_value();

    ASSERT_EQ(closed.wait_for(std::chrono::seconds(10)), std::future_status::ready);
    EXPECT_FALSE(staleTaskRan.load());
    worker.Stop();
}
