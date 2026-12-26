// FastRoute: ticks once per refresh of the display, for movements that have to look smooth. A timer cannot do this: Windows
// timers run at 64 Hz, which against a 60 Hz display skips a frame several times a second.
#pragma once

#include <QObject>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace fr::ui {

class FrameClock : public QObject {
    Q_OBJECT
public:
    explicit FrameClock(QObject* parent = nullptr);
    ~FrameClock() override;

    void start();
    void stop();
    bool isRunning() const { return running_; }

signals:
    // In the thread of the object. A tick that comes while the previous one is still waiting is dropped.
    void tick();

private:
    void run();
    static void waitForRefresh();

    std::thread thread_;  // started with the first start()
    std::mutex mutex_;
    std::condition_variable wake_;
    std::atomic<bool> running_{false};
    std::atomic<bool> quit_{false};
    std::atomic<bool> pending_{false};
};

}  // namespace fr::ui
