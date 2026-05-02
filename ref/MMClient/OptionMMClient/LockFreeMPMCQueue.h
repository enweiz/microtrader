#pragma once

#include <atomic>
#include <cstdint>

static const int MAX_QUEUE_LENGTH = 1 << 10;     // 生产者消费者模型的队列默认长度64KB

template <typename T> class LockFreeMPMCQueue
{
public:
    explicit LockFreeMPMCQueue()
        : m_head_1(0), m_head_2(0), m_tail_1(0), m_tail_2(0), _count(0)
    {
        m_data = new T[MAX_QUEUE_LENGTH];
    }

    virtual ~LockFreeMPMCQueue()
    {
        delete[] m_data;
    }

    // non-copyable
    LockFreeMPMCQueue(const LockFreeMPMCQueue<T>&) = delete;
    LockFreeMPMCQueue(const LockFreeMPMCQueue<T>&&) = delete;
    LockFreeMPMCQueue<T>& operator=(const LockFreeMPMCQueue<T>&) = delete;
    LockFreeMPMCQueue<T>& operator=(const LockFreeMPMCQueue<T>&&) = delete;

    bool try_enqueue(const T& value)
    {
        const std::uint64_t head = m_head_2.load(std::memory_order_relaxed);
        std::uint64_t tail = m_tail_1.load(std::memory_order_relaxed);

        const std::uint64_t count = tail - head;

        // count could be greater than size if between the reading of head, and the reading of tail, both head
        // and tail have been advanced
        if (count >= MAX_QUEUE_LENGTH)
        {
            return false;
        }

        if (!std::atomic_compare_exchange_strong_explicit(
            &m_tail_1, &tail, tail + 1, std::memory_order_relaxed, std::memory_order_relaxed))
        {
            return false;
        }
        std::atomic_thread_fence(std::memory_order_acquire);
        m_data[tail % MAX_QUEUE_LENGTH] = value;

        while (m_tail_2.load(std::memory_order_relaxed) != tail)
        {
            std::this_thread::yield();
        }

        // Release - read/write before can't be reordered with writes after
        // Make sure the write of the value to m_data is
        // not reordered past the write to m_tail_2
        std::atomic_thread_fence(std::memory_order_release);
        m_tail_2.store(tail + 1, std::memory_order_relaxed);

		++_count;
        return true;
    }

    bool try_dequeue(T& out)
    {
        const std::uint64_t tail = m_tail_2.load(std::memory_order_relaxed);
        std::uint64_t head = m_head_1.load(std::memory_order_relaxed);

        if (head >= tail)
        {
            return false;
        }

        if (!std::atomic_compare_exchange_strong_explicit(
            &m_head_1, &head, head + 1, std::memory_order_relaxed, std::memory_order_relaxed))
        {
            return false;
        }

        std::atomic_thread_fence(std::memory_order_acquire);
        out = m_data[head % MAX_QUEUE_LENGTH];

        while (m_head_2.load(std::memory_order_relaxed) != head)
        {
            std::this_thread::yield();
        }

        // Release - read/write before can't be reordered with writes after
        // Make sure the read of value from m_data is
        // not reordered past the write to m_head_2
        std::atomic_thread_fence(std::memory_order_release);
        m_head_2.store(head + 1, std::memory_order_relaxed);
		--_count;
        return true;
    }

	std::uint64_t getSize() const
	{
		return _count;
	}

private:
    //T m_data[MAX_QUEUE_LENGTH];
    T* m_data;

    // Make sure each index is on its own cache line
    char pad1[56];
    std::atomic<std::uint64_t> m_head_1;
    char pad2[56];
    std::atomic<std::uint64_t> m_head_2;
    char pad3[56];
    std::atomic<std::uint64_t> m_tail_1;
    char pad4[56];
    std::atomic<std::uint64_t> m_tail_2;
	char pad5[56];
	std::atomic<std::uint64_t> _count;
};
