#pragma once

#include <string>
#include <memory>
#include <atomic>
#include "order_book.hpp"

// Fallback for std::optional if not available
#if __cplusplus >= 201703L
#include <optional>
#else
// Simple optional implementation for older compilers
template<typename T>
class optional {
    bool has_value_;
    T value_;
public:
    optional() : has_value_(false) {}
    optional(const T& val) : has_value_(true), value_(val) {}
    optional(T&& val) : has_value_(true), value_(std::move(val)) {}
    
    bool has_value() const { return has_value_; }
    const T& value() const { return value_; }
    T& value() { return value_; }
    
    operator bool() const { return has_value_; }
    
    const T* operator->() const { return &value_; }
    T* operator->() { return &value_; }
    
    const T& operator*() const { return value_; }
    T& operator*() { return value_; }
};

namespace std {
    template<typename T>
    using optional = ::optional<T>;
}
#endif

namespace OrderEngine {

class OrderParser {
public:
    OrderParser();
    ~OrderParser();
    
    std::optional<std::unique_ptr<Order>> parseOrder(const std::string& json_str);
    
private:
    std::atomic<uint64_t> next_order_id_{1};
    
    OrderSide parseOrderSide(const std::string& side_str);
};

} // namespace OrderEngine
