#include "order_book.hpp"
#include <cassert>
#include <iostream>

void testLimitAddAndCancel() {
    OrderBook book(false);
    book.addOrder(1, Side::BUY, 10000, 10);
    book.addOrder(2, Side::SELL, 10100, 20);
    assert(book.activeOrderCount() == 2);

    // Duplicate ID should be ignored
    book.addOrder(1, Side::BUY, 10000, 50);
    assert(book.activeOrderCount() == 2);

    // Cancel valid order
    assert(book.cancelOrder(1) == true);
    assert(book.activeOrderCount() == 1);

    // Cancel non-existent or already-canceled order returns false
    assert(book.cancelOrder(1) == false);
    assert(book.cancelOrder(999) == false);
}

void testFifoPriceTimePriority() {
    OrderBook book(false);
    // Two Sell orders at the SAME price (10050): Order #1 arrives before Order #2
    book.addOrder(1, Side::SELL, 10050, 10);
    book.addOrder(2, Side::SELL, 10050, 10);

    // Aggressive Buy for 10 shares must fill Order #1 first, leaving Order #2 active
    book.addOrder(3, Side::BUY, 10050, 10);

    assert(book.activeOrderCount() == 1);
    assert(book.cancelOrder(1) == false); // Order #1 was filled first
    assert(book.cancelOrder(2) == true);  // Order #2 was still resting
}

void testPartialFillAndRemainderResting() {
    OrderBook book(false);
    book.addOrder(1, Side::SELL, 10000, 15);
    book.addOrder(2, Side::SELL, 10020, 15);

    // Buy 25 @ 10020 -> sweeps all 15 of #1, fills 10 of #2, leaves 5 of #2 resting
    book.addOrder(3, Side::BUY, 10020, 25);

    assert(book.activeOrderCount() == 1);
    assert(book.cancelOrder(1) == false);
    assert(book.cancelOrder(3) == false);
    assert(book.cancelOrder(2) == true); // Remaining 5 shares of #2 were still open
}

void testMarketOrderSweepAndCancelRemainder() {
    OrderBook book(false);
    book.addOrder(1, Side::SELL, 10000, 10);
    book.addOrder(2, Side::SELL, 10500, 10);

    // Market Buy for 30 shares eats both asks (20 total) and cancels remaining 10
    book.addOrder(3, Side::BUY, 0, 30, OrderType::MARKET);

    assert(book.activeOrderCount() == 0); // Must NOT rest unfilled market remainder
}

void testModifyOrderPriorityRules() {
    OrderBook book(false);
    book.addOrder(1, Side::SELL, 10050, 20);
    book.addOrder(2, Side::SELL, 10050, 20);

    // Rule 1: Reducing quantity at the SAME price keeps Order #1 ahead of Order #2
    assert(book.modifyOrder(1, 10050, 10) == true);
    book.addOrder(3, Side::BUY, 10050, 10); // Should fill modified Order #1
    assert(book.cancelOrder(1) == false);
    assert(book.activeOrderCount() == 1);   // Order #2 remains

    // Add Order #4 at 10050 (behind Order #2)
    book.addOrder(4, Side::SELL, 10050, 10);

    // Rule 2: Increasing quantity on Order #2 loses time priority (moves behind Order #4)
    assert(book.modifyOrder(2, 10050, 25) == true);
    book.addOrder(5, Side::BUY, 10050, 10); // Should fill Order #4 first now!
    assert(book.cancelOrder(4) == false);
    assert(book.cancelOrder(2) == true);  // Order #2 was pushed to the back
}

int main() {
    testLimitAddAndCancel();
    testFifoPriceTimePriority();
    testPartialFillAndRemainderResting();
    testMarketOrderSweepAndCancelRemainder();
    testModifyOrderPriorityRules();

    std::cout << "All 5 unit test suites passed successfully!\n";
    return 0;
}
