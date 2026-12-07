#pragma once
// Cola sin bloqueos de un productor (audio) y un consumidor (interfaz).

#include <atomic>
#include <vector>

namespace cumbre
{
template <typename T>
class SpscFifo
{
public:
    explicit SpscFifo (size_t capacity = 8192) : buffer (capacity + 1) {}

    /** Desde el hilo de audio. Si está lleno, descarta el dato. */
    bool push (const T& v)
    {
        const size_t w = writePos.load (std::memory_order_relaxed);
        const size_t next = (w + 1) % buffer.size();
        if (next == readPos.load (std::memory_order_acquire)) return false;
        buffer[w] = v;
        writePos.store (next, std::memory_order_release);
        return true;
    }

    /** Desde la interfaz. */
    bool pop (T& v)
    {
        const size_t r = readPos.load (std::memory_order_relaxed);
        if (r == writePos.load (std::memory_order_acquire)) return false;
        v = buffer[r];
        readPos.store ((r + 1) % buffer.size(), std::memory_order_release);
        return true;
    }

private:
    std::vector<T> buffer;
    std::atomic<size_t> writePos { 0 }, readPos { 0 };
};
} // namespace cumbre
