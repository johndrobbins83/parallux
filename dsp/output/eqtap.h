// The sound as it reaches the EQ and as it leaves the plugin, kept for the window to draw. Written on the audio thread
// with relaxed stores and nothing else, and only while a window keeps asking: left alone, it stops by itself.
#pragma once
#include <array>
#include <atomic>
#include <cstddef>

namespace px {

class EqTap
{
public:
    static constexpr int kSize = 8192;
    enum { InL, InR, OutL, OutR, kLines };

    // The window's side: asked again at least every half second.
    void ask (double sampleRate) noexcept { left_.store (int (0.5 * sampleRate), std::memory_order_relaxed); }
    unsigned count() const noexcept { return count_.load (std::memory_order_acquire); }      // how many were ever written
    // The last kSize, oldest first; false until there are that many in a row.
    bool read (int line, float* to) const noexcept
    {
        const unsigned at = count();
        if (run_.load (std::memory_order_relaxed) < kSize) return false;
        for (int i = 0; i < kSize; ++i) to[i] = kept_[std::size_t (line)][(at + unsigned (i)) % kSize].load (std::memory_order_relaxed);
        return true;
    }

    // The audio thread's: once a block, whether it is wanted; then each sample.
    bool wanted (int samples) noexcept
    {
        const int left = left_.load (std::memory_order_relaxed);
        if (left <= 0) { run_.store (0, std::memory_order_relaxed); return false; }
        left_.store (left - samples, std::memory_order_relaxed);
        return true;
    }
    void put (float inL, float inR, float outL, float outR) noexcept
    {
        const unsigned at = count_.load (std::memory_order_relaxed);
        const float all[kLines] { inL, inR, outL, outR };
        for (std::size_t k = 0; k < kLines; ++k) kept_[k][at % kSize].store (all[k], std::memory_order_relaxed);
        count_.store (at + 1, std::memory_order_release);
        if (const int run = run_.load (std::memory_order_relaxed); run < kSize) run_.store (run + 1, std::memory_order_relaxed);
    }

private:
    std::array<std::array<std::atomic<float>, std::size_t (kSize)>, std::size_t (kLines)> kept_ {};
    std::atomic<unsigned> count_ { 0 };
    std::atomic<int> left_ { 0 }, run_ { 0 };
};

} // namespace px
