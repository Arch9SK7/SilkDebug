#include "core/core.hpp"

#include <cstdarg>
#include <cstring>

#include "logger/logger.h"
#include "nn/util.h"

namespace core {
    namespace {
        constexpr int kQueueSize = 64;
        SpinLock g_queueLock;
        Request g_queue[kQueueSize];
        int g_queueHead = 0, g_queueCount = 0;
    }

    void enqueue(int action, int arg) {
        Guard g(g_queueLock);
        if (g_queueCount == kQueueSize) return;
        g_queue[(g_queueHead + g_queueCount) % kQueueSize] = {static_cast<int16_t>(action), arg};
        g_queueCount++;
    }

    int drain(Request* out, int max) {
        Guard g(g_queueLock);
        int n = 0;
        while (g_queueCount > 0 && n < max) {
            out[n++] = g_queue[g_queueHead];
            g_queueHead = (g_queueHead + 1) % kQueueSize;
            g_queueCount--;
        }
        return n;
    }

    namespace console {
        namespace {
            constexpr int kLines = 160;
            constexpr int kWidth = 160;
            SpinLock g_lock;
            char g_lines[kLines][kWidth];
            int g_start = 0, g_count = 0;
            std::atomic<uint32_t> g_gen{0};
        }

        void log(const char* fmt, ...) {
            char buf[kWidth];
            va_list args;
            va_start(args, fmt);
            nn::util::VSNPrintf(buf, sizeof(buf), fmt, args);
            va_end(args);
            {
                Guard g(g_lock);
                int idx = (g_start + g_count) % kLines;
                if (g_count == kLines) g_start = (g_start + 1) % kLines;
                else g_count++;
                std::memcpy(g_lines[idx], buf, kWidth);
                g_lines[idx][kWidth - 1] = '\0';
            }
            g_gen.fetch_add(1, std::memory_order_relaxed);
            Logger::log("[SilkDebug] %s\n", buf);
        }

        bool line(int i, char* out, int cap) {
            Guard g(g_lock);
            if (i < 0 || i >= g_count) return false;
            std::strncpy(out, g_lines[(g_start + i) % kLines], cap - 1);
            out[cap - 1] = '\0';
            return true;
        }

        int count() {
            Guard g(g_lock);
            return g_count;
        }

        uint32_t generation() { return g_gen.load(std::memory_order_relaxed); }

        void clear() {
            Guard g(g_lock);
            g_start = g_count = 0;
            g_gen.fetch_add(1, std::memory_order_relaxed);
        }
    }

    namespace {
        Snapshot g_back;
        Snapshot g_front;
        SpinLock g_snapLock;
    }

    Snapshot& snapshot_back() { return g_back; }

    void snapshot_publish() {
        Guard g(g_snapLock);
        std::memcpy(&g_front, &g_back, sizeof(Snapshot));
    }

    void snapshot_read(Snapshot& out) {
        Guard g(g_snapLock);
        std::memcpy(&out, &g_front, sizeof(Snapshot));
    }
}
