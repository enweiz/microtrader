#pragma once
#include "concurrentqueue.h"
#include "blockingconcurrentqueue.h"
#include "ProducerConsumerQueue.h"

template<typename T>
using LockFreeMPMCQueue = moodycamel::ConcurrentQueue<T>;
template<typename T>
using BlockingLockFreeMPMCQueue = moodycamel::BlockingConcurrentQueue<T>;
template<typename T>
using LockFreeSPSCQueue = folly::ProducerConsumerQueue<T>;
