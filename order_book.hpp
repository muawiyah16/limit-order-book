#pragma once

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <list>
#include <map>
#include <vector>

enum class Side { BUY, SELL };
enum class OrderType { LIMIT, MARKET };

struct Order {
    uint64_t id;
    Side side;
    OrderType type;
    int64_t price;     // Ignored for MARKET orders
    uint32_t quantity;
};

class OrderBook {
private:
    std::map<int64_t, std::list<Order>, std::greater<int64_t>> bids_;
    std::map<int64_t, std::list<Order>> asks_;

    struct OrderLocation {
        bool active = false;
        Side side = Side::BUY;
        int64_t price = 0;
        std::list<Order>::iterator iter{};
    };

    // Flat O(1) direct-indexed array instead of heap-allocating std::unordered_map
    std::vector<OrderLocation> order_lookup_;
    size_t active_count_ = 0;
    bool verbose_;

    void ensureCapacity(uint64_t id) {
        if (id >= order_lookup_.size()) {
            order_lookup_.resize(static_cast<size_t>(id) * 2 + 1);
        }
    }

    template <typename BookMap, typename CanMatchFn>
    void matchAgainstBook(uint64_t incoming_id, Side incoming_side, OrderType type,
                          uint32_t& qty, BookMap& opposite_book, CanMatchFn can_match) {
        while (qty > 0 && !opposite_book.empty()) {
            auto best_it = opposite_book.begin();
            int64_t book_price = best_it->first;

            if (type == OrderType::LIMIT && !can_match(book_price)) break;

            auto& orders_at_price = best_it->second;
            while (qty > 0 && !orders_at_price.empty()) {
                Order& resting = orders_at_price.front();
                uint32_t trade_qty = std::min(qty, resting.quantity);

                if (verbose_) {
                    std::cout << "[TRADE] " << (incoming_side == Side::BUY ? "Buy #" : "Sell #")
                              << incoming_id << " matched "
                              << (incoming_side == Side::BUY ? "Sell #" : "Buy #")
                              << resting.id << " | Price: " << book_price
                              << " | Qty: " << trade_qty << "\n";
                }

                qty -= trade_qty;
                resting.quantity -= trade_qty;

                if (resting.quantity == 0) {
                    order_lookup_[resting.id].active = false;
                    --active_count_;
                    orders_at_price.pop_front();
                }
            }

            if (orders_at_price.empty()) {
                opposite_book.erase(best_it);
            }
        }
    }

    template <typename BookMap>
    void restOrder(uint64_t id, Side side, OrderType type, int64_t price, uint32_t qty,
                   BookMap& same_book) {
        Order order{id, side, type, price, qty};
        auto& level_list = same_book[price];
        level_list.push_back(order);
        order_lookup_[id] = {true, side, price, std::prev(level_list.end())};
        ++active_count_;
    }

public:
    explicit OrderBook(bool verbose = true, size_t initial_capacity = 200'000)
        : order_lookup_(initial_capacity), verbose_(verbose) {}

    void addOrder(uint64_t id, Side side, int64_t price, uint32_t qty,
                  OrderType type = OrderType::LIMIT) {
        if (qty == 0) return;
        ensureCapacity(id);
        if (order_lookup_[id].active) return;

        if (side == Side::BUY) {
            matchAgainstBook(id, side, type, qty, asks_,
                             [price](int64_t ask_price) { return price >= ask_price; });
            if (qty > 0) {
                if (type == OrderType::LIMIT) {
                    restOrder(id, side, type, price, qty, bids_);
                } else if (verbose_) {
                    std::cout << "[CANCEL] Unfilled Market Buy #" << id
                              << " remainder canceled (Qty: " << qty << ")\n";
                }
            }
        } else {
            matchAgainstBook(id, side, type, qty, bids_,
                             [price](int64_t bid_price) { return price <= bid_price; });
            if (qty > 0) {
                if (type == OrderType::LIMIT) {
                    restOrder(id, side, type, price, qty, asks_);
                } else if (verbose_) {
                    std::cout << "[CANCEL] Unfilled Market Sell #" << id
                              << " remainder canceled (Qty: " << qty << ")\n";
                }
            }
        }
    }

    bool cancelOrder(uint64_t id) {
        if (id >= order_lookup_.size() || !order_lookup_[id].active) return false;

        auto& loc = order_lookup_[id];
        if (loc.side == Side::BUY) {
            auto& level_list = bids_[loc.price];
            level_list.erase(loc.iter);
            if (level_list.empty()) bids_.erase(loc.price);
        } else {
            auto& level_list = asks_[loc.price];
            level_list.erase(loc.iter);
            if (level_list.empty()) asks_.erase(loc.price);
        }
        loc.active = false;
        --active_count_;
        return true;
    }

    bool modifyOrder(uint64_t id, int64_t new_price, uint32_t new_qty) {
        if (new_qty == 0) return cancelOrder(id);
        if (id >= order_lookup_.size() || !order_lookup_[id].active) return false;

        auto& loc = order_lookup_[id];
        Side side = loc.side;

        if (new_price == loc.price && new_qty <= loc.iter->quantity) {
            loc.iter->quantity = new_qty;
            return true;
        }

        cancelOrder(id);
        addOrder(id, side, new_price, new_qty, OrderType::LIMIT);
        return true;
    }

    size_t activeOrderCount() const { return active_count_; }

    void printTopLevels(size_t depth = 5) const {
        std::cout << "--- TOP ASKS (Lowest First) ---\n";
        size_t count = 0;
        for (const auto& [price, orders] : asks_) {
            if (count++ >= depth) break;
            uint64_t total_qty = 0;
            for (const auto& o : orders) total_qty += o.quantity;
            std::cout << "Price: " << price << " | Qty: " << total_qty << "\n";
        }

        std::cout << "--- TOP BIDS (Highest First) ---\n";
        count = 0;
        for (const auto& [price, orders] : bids_) {
            if (count++ >= depth) break;
            uint64_t total_qty = 0;
            for (const auto& o : orders) total_qty += o.quantity;
            std::cout << "Price: " << price << " | Qty: " << total_qty << "\n";
        }
    }
};
