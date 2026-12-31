#include <cassert>
#include <cstdint>
#include <iostream>
#include <map>
#include <optional>
#include <unordered_map>

enum class Side { Buy, Sell };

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

int main() {
    { OrderBook b; assert(!b.best_bid()); assert(!b.best_ask()); }

    { OrderBook b;                              // best prices, level totals
      assert(b.add(1, Side::Buy, 100, 10));
      assert(b.add(2, Side::Buy, 101, 5));
      assert(b.add(3, Side::Buy, 101, 7));
      assert(b.add(4, Side::Sell, 103, 4));
      assert(b.add(5, Side::Sell, 102, 6));
      assert((b.best_bid() == Level{101, 12}));
      assert((b.best_ask() == Level{102, 6}));

      assert(b.cancel(2));                      // level shrinks
      assert((b.best_bid() == Level{101, 7}));
      assert(b.cancel(3));                      // level disappears
      assert((b.best_bid() == Level{100, 10}));
      assert(!b.cancel(3));                     // already gone

      assert(b.execute(5, 2));                  // partial fill
      assert((b.best_ask() == Level{102, 4}));
      assert(!b.execute(5, 99));                // too many, no change
      assert((b.best_ask() == Level{102, 4}));
      assert(b.execute(5, 4));                  // fully filled
      assert((b.best_ask() == Level{103, 4}));
      assert(!b.cancel(5)); }

    { OrderBook b;                              // bad input
      assert(b.add(1, Side::Buy, 100, 10));
      assert(!b.add(1, Side::Sell, 200, 5));    // id in use
      assert(!b.add(2, Side::Buy, 100, 0));     // zero quantity
      assert(!b.execute(1, 0));
      assert(!b.execute(9, 1));
      assert(!b.modify(9, 100, 1));
      assert(!b.modify(1, 100, 0));
      assert((b.best_bid() == Level{100, 10}));
      assert(!b.best_ask()); }

    { OrderBook b;                              // modify
      assert(b.add(1, Side::Sell, 50, 10));
      assert(b.add(2, Side::Sell, 51, 3));
      assert(b.modify(1, 52, 8));               // price moves away
      assert((b.best_ask() == Level{51, 3}));
      assert(b.modify(2, 51, 9));               // same price, new size
      assert((b.best_ask() == Level{51, 9}));
      assert(b.cancel(2));
      assert((b.best_ask() == Level{52, 8}));
      assert(b.cancel(1));
      assert(!b.best_ask());
      assert(b.add(1, Side::Buy, 40, 1));       // id free again
      assert((b.best_bid() == Level{40, 1})); }
    
    { OrderBook b;                              // execute on the buy side
      assert(b.add(1, Side::Buy, 100, 10));
      assert(b.add(2, Side::Buy, 100, 5));
      assert(b.execute(1, 4));
      assert((b.best_bid() == Level{100, 11}));
      assert(b.cancel(1));                      // only 6 were left
      assert((b.best_bid() == Level{100, 5}));
      assert(b.execute(2, 5));
      assert(!b.best_bid()); }
      
    std::cout << "all passed\n";
}