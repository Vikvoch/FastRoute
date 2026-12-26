#include "ui/widgets/FrameClock.h"

#include <chrono>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

namespace fr::ui {

FrameClock::FrameClock(QObject* parent) : QObject(parent) {}

FrameClock::~FrameClock() {
    {
        const std::lock_guard lock(mutex_);
        quit_ = true;
    }
    wake_.notify_one();
    if (thread_.joinable()) thread_.join();
}

void FrameClock::start() {
    {
        const std::lock_guard lock(mutex_);
        running_ = true;
    }
    if (!thread_.joinable()) thread_ = std::thread([this] { run(); });
    wake_.notify_one();
}

void FrameClock::stop() { running_ = false; }

void FrameClock::waitForRefresh() {
    using namespace std::chrono;
    const auto before = steady_clock::now();
#ifdef Q_OS_WIN
    const bool waited = SUCCEEDED(DwmFlush());  // returns after the next frame of the desktop
#else
    const bool waited = false;
#endif
    // Without a display to wait for (remote session, screen off) it can return at once.
    if (!waited || steady_clock::now() - before < milliseconds(1)) std::this_thread::sleep_for(milliseconds(waited ? 2 : 16));
}

void FrameClock::run() {
    while (!quit_) {
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return running_ || quit_; });
        }
        if (quit_) return;
        waitForRefresh();
        if (!running_ || pending_.exchange(true)) continue;
        QMetaObject::invokeMethod(this, [this] {
            pending_ = false;
            if (running_) emit tick();
        }, Qt::QueuedConnection);
    }
}

}  // namespace fr::ui
