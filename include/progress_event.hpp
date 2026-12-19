#pragma once

#include <atomic>
#include <string>

class ProgressEvent
{
private:
    ProgressEvent() {}
    std::atomic<int> _current = 0;
    std::atomic<int> _max = 60;
    std::atomic<double> _now = 0;
    std::atomic<double> _total = 0;
    std::atomic<double> _speed = 0;
    std::atomic<long> _status_code = 0;
    std::atomic<bool> _interupt = false;

public:
    ProgressEvent(const ProgressEvent&) = delete;
    ProgressEvent& operator=(const ProgressEvent&) = delete;
    ProgressEvent(ProgressEvent&&) = delete;
    ProgressEvent& operator=(ProgressEvent&&) = delete;

    static auto& instance()
    {
        static ProgressEvent event;
        return event;
    }

    // Only written by the worker, consumed after join on the UI thread.
    std::string notice;

    void reset()
    {
        notice.clear();
        _current = 0;
        _max = 60;
        _now = 0;
        _total = 0;
        _speed = 0;
        _status_code = 0;
        _interupt = false;
    }

    inline void setTotalSteps(int steps) { _max = steps; }
    inline void setTotalCount(double total) { _total = total; }
    inline void setSpeed(double speed) { _speed = speed; }
    inline void setStep(int step) { _current = step; }
    inline void setStatusCode(long status_code) { _status_code = status_code; }
    inline void incrementStep(int increment) { _current += increment; }
    inline void setNow(double now) { _now = now; }
    inline int getStep() { return _current; }
    inline double getNow() { return _now; }
    inline int getMax() { return _max; }
    inline double getTotal() { return _total; }
    inline double getSpeed() { return _speed; }
    inline double getStatusCode() { return _status_code; }
    inline void setInterupt(bool interupt) { _interupt = interupt; }
    inline bool getInterupt() { return _interupt; }
};
