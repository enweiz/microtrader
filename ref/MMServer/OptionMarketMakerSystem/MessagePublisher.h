/*************************************************************************
	> File Name: OptionMarketMakerSystem/MessagePublisher.h
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Tue 01 Jan 2019 01:46:03 PM CST
 ************************************************************************/
#pragma once
#include "MessageSubscriber.h"

using namespace std;

template<typename T>
class MessagePublisher
{
public:
    using Type = decay_t<T>;
    using Subscriber = MessageSubscriber<Type>*;

    void addSubscriber(Subscriber subscriber_)
    {
        std::unique_lock<std::shared_mutex> lck(_mutex);
        for (auto subscriber : _subscribers)
        {
            if (subscriber == subscriber_) return;
        }
        _subscribers.push_back(subscriber_);
    }
    void removeSubscriber(Subscriber subscriber_)
    {
        std::unique_lock<std::shared_mutex> lck(_mutex);
        _subscribers.erase(std::remove(_subscribers.begin(), _subscribers.end(), subscriber_), _subscribers.end());
    }

    void publish(Type const& t_) const
    {
        std::shared_lock<std::shared_mutex> lck(_mutex);
        for (auto subscriber : _subscribers)
        {
            if (subscriber)
            {
                subscriber->onMessage(t_);
            }
        }
    }

    Type getSnapshot() const
    {
        std::unique_lock<std::mutex> lck(_snapshotMutex);
        return _snapshot;
    }

    void setSnapshot(Type const& t_)
    {
        std::unique_lock<std::mutex> lck(_snapshotMutex);
        _snapshot = t_;
    }

private:

    std::vector<Subscriber> _subscribers;
    mutable std::shared_mutex _mutex;
    Type _snapshot;
    mutable std::mutex _snapshotMutex;
};
