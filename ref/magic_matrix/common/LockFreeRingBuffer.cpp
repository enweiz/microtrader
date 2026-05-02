#include"LockFreeRingBuffer.h"
#include"../common/msg.h"
using namespace magic_matrix::common;

template class LockFreeRingBuffer<event>;
template class LockFreeRingBuffer<Order>;
template class LockFreeRingBuffer<Quote>;
template class LockFreeRingBuffer<Trade>;
template class LockFreeRingBuffer<Position>;
template class LockFreeRingBuffer<mm_quote>;

template<typename T>
bool LockFreeRingBuffer<T>::init(int len)
{
	if (len <= 1)
		return false;

	int res = len & (len - 1);
	if (res == 0)
		index_mode = 0;
	else
		index_mode = 1;

	this->ring_size = len;
	this->prod.head = 0;
	this->prod.tail = 0;

	this->cons.head = 0;
	this->cons.tail = 0;
	sequence.m_sequence = 0;
	return true;
}

template<typename T>
void LockFreeRingBuffer<T>::add_sequence(bool is_single_p)
{
	uint64_t temp_sequence, next_sequence;
	bool success = false;
	do
	{
		temp_sequence = sequence.m_sequence;
		next_sequence = temp_sequence + 1;

		if (is_single_p)
		{
			++sequence.m_sequence;
			break;
		}

		success = CAS(&(sequence.m_sequence), temp_sequence, next_sequence);
	} while (success == false);
}

template<typename T>
void LockFreeRingBuffer<T>::push(T &data, bool is_single_p)
{
	uint64_t prod_head, prod_next;
	bool success = false;
	do
	{
		prod_head = prod.head;
		if (index_mode == 0)
			prod_next = (prod_head + 1) & (ring_size - 1);
		else
			prod_next = (prod_head + 1) % (ring_size);

		if (prod_next == prod.tail)
			continue;

		if (is_single_p)
		{
			prod.head = prod_next;
			break;
		}

		success = CAS(&(prod.head), prod_head, prod_next);
	} while (success == false);
	//copy
	this->ring[prod_next] = data;
	/*
	* If there are other enqueues in progress that preceded us,
	* we need to wait for them to complete
	*/
	if (!is_single_p)
	{
		while (prod.tail != prod_head)
			;
	}
	this->prod.tail = prod_next;

	add_sequence(is_single_p);
}

template<typename T>
uint64_t LockFreeRingBuffer<T>::get_next(bool is_single_p)
{
	uint64_t prod_head, prod_next;
	bool success = false;
	do
	{
		prod_head = prod.head;
		if (index_mode == 0)
			prod_next = (prod_head + 1) & (ring_size - 1);
		else
			prod_next = (prod_head + 1) % (ring_size);

		if (is_single_p)
		{
			prod.head = prod_next;
			break;
		}

		success = CAS(&(prod.head), prod_head, prod_next);
	} while (success == false);
	//copy
	return prod_next;
}

template<typename T>
void LockFreeRingBuffer<T>::publish(uint64_t index, bool is_single_p)
{
	uint64_t prod_tail, prod_tail_next;
	do
	{
		prod_tail = prod.tail;
		if (index_mode == 0)
			prod_tail_next = (prod_tail + 1) & (ring_size - 1);
		else
			prod_tail_next = (prod_tail + 1) % (ring_size);

		if (prod_tail_next == index || is_single_p)
		{
			prod.tail = prod_tail_next;
			break;
		}
		else
			continue;

	} while (1);

	add_sequence(is_single_p);
}

template<typename T>
bool LockFreeRingBuffer<T>::copy_pop(T &data, bool is_single_c)
{

	uint64_t cons_head, prod_tail;
	uint64_t cons_next, entries;
	bool success = false;
	do
	{
		cons_head = this->cons.head;
		prod_tail = this->prod.tail;

		entries = (prod_tail - cons_head);

		/* Set the actual entries for dequeue */
		if (1 > entries)
		{
			return false;
		}
		if (index_mode == 0)
			cons_next = (cons_head + 1) & (ring_size - 1);
		else
			cons_next = (cons_head + 1) % (ring_size);
		if (is_single_c)
		{
			cons.head = cons_next;
			break;
		}
		success = CAS(&(cons.head), cons_head, cons_next);
	} while (success == false);

	data = ring[cons_next];

	if (!is_single_c)
	{
		while (cons.tail != cons_head)
			;
	}
	cons.tail = cons_next;
	return true;

}

template<typename T>
bool LockFreeRingBuffer<T>::ref_pop(T* &data, uint64_t &index, bool is_single_c)
{

	uint64_t cons_head, prod_tail;
	uint64_t cons_next, entries;
	bool success = false;
	do
	{
		cons_head = this->cons.head;
		prod_tail = this->prod.tail;

		entries = (prod_tail - cons_head);

		/* Set the actual entries for dequeue */
		if (1 > entries)
		{
			return false;
		}
		if (index_mode == 0)
			cons_next = (cons_head + 1) & (ring_size - 1);
		else
			cons_next = (cons_head + 1) % (ring_size);
		if (is_single_c)
		{
			cons.head = cons_next;
			break;
		}
		success = CAS(&(cons.head), cons_head, cons_next);
	} while (success == false);

	data = &ring[cons_next];
	index = cons_next;

	if (!is_single_c)
	{
		while (cons.tail != cons_head)
			;
	}
	cons.tail = cons_next;
	return true;

}

template<typename T>
T* LockFreeRingBuffer<T>::get_by_sequence(const uint64_t sequence)
{
	if (index_mode == 0)
		return &ring[sequence & (ring_size - 1)];
	else
		return &ring[sequence % (ring_size)];
}