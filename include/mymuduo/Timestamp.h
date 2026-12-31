#pragma once
#include "copyable.h"
#include <cstdint>
#include <string>

class Timestamp : public copyable {
public:
    Timestamp();
    explicit Timestamp(int64_t microSecondsSinceEpoth);
    static Timestamp now();
    std::string tostring() const;

    static const int kMicroSecondsPerSecond = 1000 * 1000;
    int64_t microSecondsSinceEpoch() const { return microSecondsSinceEpoch_; }
    static Timestamp invalid() { return Timestamp(); }

    bool valid();

private:
    int64_t microSecondsSinceEpoch_;
};
inline Timestamp addTime(Timestamp timestamp, double seconds) {
    int64_t delta = static_cast<int64_t>(seconds * Timestamp::kMicroSecondsPerSecond);
    return Timestamp(timestamp.microSecondsSinceEpoch() + delta);
}

inline bool operator<(Timestamp lhs, Timestamp rhs) {
    return lhs.microSecondsSinceEpoch() < rhs.microSecondsSinceEpoch();
}

inline bool operator==(Timestamp lhs, Timestamp rhs) {
    return lhs.microSecondsSinceEpoch() == rhs.microSecondsSinceEpoch();
}
