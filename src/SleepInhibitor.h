#pragma once

#include <QObject>
#include <cstdint>

// Prevents display sleep while video is actively playing; automatically releases
// on pause, stop, audio-only playback, EOF, or destruction.
class SleepInhibitor : public QObject {
    Q_OBJECT

public:
    explicit SleepInhibitor(QObject *parent = nullptr);
    ~SleepInhibitor() override;

    SleepInhibitor(const SleepInhibitor &) = delete;
    SleepInhibitor &operator=(const SleepInhibitor &) = delete;

    bool isInhibited() const { return inhibited_; }
    void setInhibited(bool inhibit);

private:
    void acquire();
    void release();

    bool inhibited_ = false;
    uint32_t platformCookie_ = 0;
};
