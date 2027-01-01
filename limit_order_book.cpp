#include <algorithm>
#include <cstdint>
#include <iostream>
#include <list>
#include <map>
#include <unordered_map>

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
    // Bids: highest price first (std::greater)
    std::map<int64_t, std::list<Order>, std::greater<int64_t>> bids_;
    // Asks: lowest price first (default std::less)
    std::map<int64_t, std::list<Order>> asks_;

    // Fast O(1) lookup by order_id -> stores Side, Price, and iterator into the list
    struct OrderLocation {
        Side side;
        int64_t price;
        std::list<Order>::iterator iter;
    };
    std::unordered_map<uint64_t, OrderLocation> order_lookup_;

public:
    void addOrder(uint64_t id, Side side, int64_t price, uint32_t qty,
                  OrderType type = OrderType::LIMIT) {
        if (qty == 0 || order_lookup_.count(id)) return; // Guard zero qty & duplicate IDs

        if (side == Side::BUY) {
            // Match against lowest asks first
            while (qty > 0 && !asks_.empty()) {
                auto best_ask_it = asks_.begin();
                int64_t ask_price = best_ask_it->first;

                // LIMIT orders stop if price doesn't cross; MARKET orders ignore price
                if (type == OrderType::LIMIT && price < ask_price) break;

                auto& orders_at_price = best_ask_it->second;
                while (qty > 0 && !orders_at_price.empty()) {
                    Order& resting = orders_at_price.front();
                    uint32_t trade_qty = std::min(qty, resting.quantity);

                    std::cout << "[TRADE] Buy #" << id << " matched Sell #" << resting.id
                              << " | Price: " << ask_price << " | Qty: " << trade_qty << "\n";

                    qty -= trade_qty;
                    resting.quantity -= trade_qty;

                    if (resting.quantity == 0) {
                        order_lookup_.erase(resting.id);
                        orders_at_price.pop_front();
                    }
                }
                if (orders_at_price.empty()) {
                    asks_.erase(best_ask_it);
                }
            }

            // Only LIMIT orders rest on the book; unfilled MARKET remainder is canceled
            if (qty > 0) {
                if (type == OrderType::LIMIT) {
                    Order order{id, side, type, price, qty};
                    auto& level_list = bids_[price];
                    level_list.push_back(order);
                    order_lookup_[id] = {side, price, std::prev(level_list.end())};
                } else {
                    std::cout << "[CANCEL] Unfilled Market Buy #" << id
                              << " remainder canceled (Qty: " << qty << ")\n";
                }
            }
        } else {
            // Match against highest bids first
            while (qty > 0 && !bids_.empty()) {
                auto best_bid_it = bids_.begin();
                int64_t bid_price = best_bid_it->first;

                // LIMIT orders stop if price doesn't cross; MARKET orders ignore price
                if (type == OrderType::LIMIT && price > bid_price) break;

                auto& orders_at_price = best_bid_it->second;
                while (qty > 0 && !orders_at_price.empty()) {
                    Order& resting = orders_at_price.front();
                    uint32_t trade_qty = std::min(qty, resting.quantity);

                    std::cout << "[TRADE] Sell #" << id << " matched Buy #" << resting.id
                              << " | Price: " << bid_price << " | Qty: " << trade_qty << "\n";

                    qty -= trade_qty;
                    resting.quantity -= trade_qty;

                    if (resting.quantity == 0) {
                        order_lookup_.erase(resting.id);
                        orders_at_price.pop_front();
                    }
                }
                if (orders_at_price.empty()) {
                    bids_.erase(best_bid_it);
                }
            }

            // Only LIMIT orders rest on the book; unfilled MARKET remainder is canceled
            if (qty > 0) {
                if (type == OrderType::LIMIT) {
                    Order order{id, side, type, price, qty};
                    auto& level_list = asks_[price];
                    level_list.push_back(order);
                    order_lookup_[id] = {side, price, std::prev(level_list.end())};
                } else {
                    std::cout << "[CANCEL] Unfilled Market Sell #" << id
                              << " remainder canceled (Qty: " << qty << ")\n";
                }
            }
        }
    }

    bool cancelOrder(uint64_t id) {
        auto it = order_lookup_.find(id);
        if (it == order_lookup_.end()) return false;

        auto [side, price, list_iter] = it->second;
        if (side == Side::BUY) {
            auto& level_list = bids_[price];
            level_list.erase(list_iter);
            if (level_list.empty()) bids_.erase(price);
        } else {
            auto& level_list = asks_[price];
            level_list.erase(list_iter);
            if (level_list.empty()) asks_.erase(price);
        }
        order_lookup_.erase(it);
        return true;
    }

    bool modifyOrder(uint64_t id, int64_t new_price, uint32_t new_qty) {
        if (new_qty == 0) return cancelOrder(id);

        auto it = order_lookup_.find(id);
        if (it == order_lookup_.end()) return false;

        auto [side, old_price, list_iter] = it->second;

        // Rule 1: Reducing quantity at the SAME price preserves FIFO time priority
        if (new_price == old_price && new_qty <= list_iter->quantity) {
            list_iter->quantity = new_qty;
            return true;
        }

        // Rule 2: Changing price or increasing quantity loses time priority (Cancel + Re-add)
        cancelOrder(id);
        addOrder(id, side, new_price, new_qty, OrderType::LIMIT);
        return true;
    }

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

int main() {
    OrderBook book;
    book.addOrder(1, Side::BUY, 10050, 10);
    book.addOrder(2, Side::BUY, 10075, 25);
    book.addOrder(3, Side::SELL, 10100, 15);
    book.addOrder(4, Side::SELL, 10125, 30);

    std::cout << "Initial Book:\n";
    book.printTopLevels();

    // Test 1: Modify Order 4 (reduce qty from 30 -> 20 at same price)
    std::cout << "\nModifying Order 4 (Qty 30 -> 20 at 10125)...\n";
    book.modifyOrder(4, 10125, 20);
    book.printTopLevels();

    // Test 2: Market Buy Order for 50 shares (eats 15 @ 10100 + 20 @ 10125, cancels 15 unfilled)
    std::cout << "\nExecuting Market Buy Order 5 (Qty: 50)...\n";
    book.addOrder(5, Side::BUY, 0, 50, OrderType::MARKET);
    book.printTopLevels();

    return 0;
}
