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

    struct OrderLocation {
        Side side;
        int64_t price;
        std::list<Order>::iterator iter;
    };
    std::unordered_map<uint64_t, OrderLocation> order_lookup_;
    bool verbose_;

    // Unified matching engine for both sides of the book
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
                    order_lookup_.erase(resting.id);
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
        order_lookup_[id] = {side, price, std::prev(level_list.end())};
    }

public:
    explicit OrderBook(bool verbose = true) : verbose_(verbose) {}

    void addOrder(uint64_t id, Side side, int64_t price, uint32_t qty,
                  OrderType type = OrderType::LIMIT) {
        if (qty == 0 || order_lookup_.count(id)) return;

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

    std::cout << "\nModifying Order 4 (Qty 30 -> 20 at 10125)...\n";
    book.modifyOrder(4, 10125, 20);
    book.printTopLevels();

    std::cout << "\nExecuting Market Buy Order 5 (Qty: 50)...\n";
    book.addOrder(5, Side::BUY, 0, 50, OrderType::MARKET);
    book.printTopLevels();

    return 0;
}
