#include <iostream>
#include <map>
#include <list>
#include <unordered_map>
#include <cstdint>

enum class Side { BUY, SELL };

struct Order {
    uint64_t id;
    Side side;
    int64_t price;     // Store price in paise/ticks (integer, never float/double!)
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
    void addOrder(uint64_t id, Side side, int64_t price, uint32_t qty) {
        if (order_lookup_.count(id)) return; // Duplicate ID guard

        Order order{id, side, price, qty};
        if (side == Side::BUY) {
            auto& level_list = bids_[price];
            level_list.push_back(order);
            order_lookup_[id] = {side, price, std::prev(level_list.end())};
        } else {
            auto& level_list = asks_[price];
            level_list.push_back(order);
            order_lookup_[id] = {side, price, std::prev(level_list.end())};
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

    book.printTopLevels();

    std::cout << "\nCanceling Order 2...\n";
    book.cancelOrder(2);
    book.printTopLevels();
    return 0;
}
