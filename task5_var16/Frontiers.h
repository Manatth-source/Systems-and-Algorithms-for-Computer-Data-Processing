#pragma once

#include <deque>
#include <utility>


namespace core
{

template <class T>
class ICandidates {
public:
    virtual ~ICandidates() = default;
    virtual void push(T item) = 0;
    virtual T pop() = 0;
    virtual bool empty() const = 0;
};

// An abstract class for traversals via a queue or stack.
template <class T>
class DequeCandidates : public ICandidates<T> {
public:
    void push(T item) override final { items_.push_back(std::move(item)); }
    bool empty() const override final { return items_.empty(); }

protected:
    std::deque<T> items_;
};


template <class T>
class FifoFrontier final : public DequeCandidates<T> {
public:
    T pop() override {
        T item = std::move(this->items_.front());
        this->items_.pop_front();
        return item;
    }
};


template <class T>
class LifoFrontier final : public DequeCandidates<T> {
public:
    T pop() override {
        T item = std::move(this->items_.back());
        this->items_.pop_back();
        return item;
    }
};

} // namespace core
