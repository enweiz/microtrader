//
// Created by YangLei on 2020-01-23.
//

#ifndef __LOCK_FREE_RINGBUFFER_H__
#define __LOCK_FREE_RINGBUFFER_H__

#include <cstdint>
#include <atomic>

#ifdef __linux__
#define CAS(v,old_v,new_v) __sync_bool_compare_and_swap (v,old_v,new_v)
#else
#include <winsock2.h>
#include <windows.h>
#if defined(_WIN64) || ((_WIN32_WINNT >= 0x0502) && defined(_WINBASE_) && !defined(_MANAGED))
#define CAS(des, old_v, new_v) InterlockedCompareExchange((uint64_t *)des,new_v, old_v) == old_v
#else
#define CAS(des, old_v, new_v) _InterlockedCompareExchange((unsigned long *)des,new_v, old_v) == old_v
#endif
#endif

template<typename T>
class LockFreeRingBuffer
{
public:
	bool init(int len);

	void push(T &data, bool is_single_p = false);

	uint64_t get_next(bool is_single_p = false);

	void publish(uint64_t index, bool is_single_p = false);
	
	bool copy_pop(T &data, bool is_single_c = false);
	bool ref_pop(T* &data, uint64_t &index, bool is_single_c = false);

	T* get_by_sequence(const uint64_t sequence);
	void add_sequence(bool is_single_p = false);

public:
	/** Ring producer status. */
	struct prod
	{
		volatile uint64_t head;  /**< Producer head. */
		volatile uint64_t tail;  /**< Producer tail. */
		int64_t appending[6];
	} prod;

	/** Ring consumer status. */
	struct cons
	{
		volatile uint64_t head;  /**< Consumer head. */
		volatile uint64_t tail;  /**< Consumer tail. */
		int64_t appending[6];
	} cons;

	struct seq
	{
		volatile uint64_t m_sequence;
		int64_t appending[7];
	}sequence;

	int64_t ring_size;
	int64_t index_mode;
	int64_t appending[6];
	T ring[0];
};
#endif
