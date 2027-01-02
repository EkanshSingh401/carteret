#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <unordered_map>

enum class Side : uint8_t { Buy, Sell };

struct Level {
    int64_t price = 0;
    int64_t qty = 0;      // total shares at this price
    bool operator==(const Level&) const = default;
};

class OrderBook {
public:
    bool add(uint64_t id, Side side, int64_t price, int64_t qty) { 
        if (qty <= 0 || orders_.count(id)) {
            return false;
        }
        
        orders_[id] = Order{side, price, qty};
        
        if (side == Side::Buy) {
            bids_[price] += qty;
        }
        
        else {
            asks_[price] += qty;
        }
        
        return true;
    }
    
    bool cancel(uint64_t id) {
        auto it = orders_.find(id);
        
        if (it == orders_.end()) {
            return false;
        }
        
        Order& order = it->second;
        
        if (order.side == Side::Buy) {
            bids_[order.price] -= order.qty;
            
            if (bids_[order.price] == 0) {
                bids_.erase(order.price);
            }
        }
        
        else {
            asks_[order.price] -= order.qty;
            
            if (asks_[order.price] == 0) {
                asks_.erase(order.price);
            }
        }
        
        orders_.erase(it);
        
        return true;
    }
    
    bool modify(uint64_t id, int64_t price, int64_t qty) {
        auto it = orders_.find(id);
        
        if (qty <= 0 || it == orders_.end()) {
            return false;
        }
        
        Side side = it->second.side;    //copy, cancel erases the order
        
        cancel(id);
        
        return add(id, side, price, qty);
    }
    
    bool execute(uint64_t id, int64_t qty) {
        auto it = orders_.find(id);
        
        if (it == orders_.end()) {
            return false;
        }
        
        Order& order = it->second;
        
        if (qty <= 0 || qty > order.qty) {
            return false;
        }
        
        if (qty == order.qty) {
            return cancel(id);
        }
        
        order.qty -= qty;
        
        if (order.side == Side::Buy) {
            bids_[order.price] -= qty;
        }
        
        else {
            asks_[order.price] -= qty;
        }
        
        return true;
    }
    
    std::optional<Level> best_bid() const {
        if (bids_.empty()) {
            return std::nullopt;
        }
        
        return Level{bids_.rbegin()->first, bids_.rbegin()->second};
    }
    
    std::optional<Level> best_ask() const {
        if (asks_.empty()) {
            return std::nullopt;
        }
        
        return Level{asks_.begin()->first, asks_.begin()->second};
    }

private:
    struct Order {
        Side side = Side::Buy;
        int64_t price = 0;
        int64_t qty = 0;
    };
    
    std::unordered_map<uint64_t, Order> orders_;    //id to Order
    std::map<int64_t, int64_t> bids_;   //price to qty
    std::map<int64_t, int64_t> asks_;   //price to qty
};
