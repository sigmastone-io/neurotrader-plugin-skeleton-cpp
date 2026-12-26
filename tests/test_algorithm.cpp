// SPDX-FileCopyrightText: 2026 Sigmastone OÜ
// SPDX-License-Identifier: MIT-0

// The decisions of the example, tried without Neurotrader. Each test says what the algorithm
// sees at a step, and looks at the orders that come back.

#include <unordered_map>
#include <vector>

#include "algorithm.hpp"
#include "testing.hpp"

namespace {

const nt::Ticker pair = testing::ticker("BTC", "EUR");

// The rules of a venue: prices in cents, quantities in thousandths, and no order under 5 EUR.
const std::unordered_map<nt::Id, nt::InstrumentRules> venue = {
    {pair.id,
     {.price_tick = nt::Decimal("0.01"),
      .quantity_step = nt::Decimal("0.001"),
      .notional_min = nt::Decimal("5")}}};

// One step at a close and an average, with the balances given.
std::vector<testing::Order> step(testing::Run<Trend> &run, const char *close, double average,
                                 const char *base, const char *quote) {
  return run.step({.candles = {{pair, {close}}},
                   .holdings = {{pair.base, base}, {pair.quote, quote}},
                   .indicators = {{"trend", average}}});
}

// What a cross below the average sells of a balance.
std::vector<testing::Order> sold(const char *base) {
  testing::Run<Trend> run({pair}, venue);
  step(run, "120", 110.0, base, "0");
  return step(run, "100", 110.0, base, "0");
}

} // namespace

TEST_CASE("it waits for the average, and for something to cross from") {
  testing::Run<Trend> run({pair}, venue);
  // The average is declared and has no value yet: it is still warming up.
  CHECK(run.step({.candles = {{pair, {"100"}}}, .holdings = {{pair.quote, "1000"}}}).empty());
  // The first step with an average has nothing before it to cross from.
  CHECK(step(run, "100", 90.0, "0", "1000").empty());
}

TEST_CASE("it buys a crossing once, with what it commits of the cash") {
  testing::Run<Trend> run({pair}, venue);
  step(run, "100", 110.0, "0", "1000");
  const auto orders = step(run, "120", 110.0, "0", "1000");
  REQUIRE(orders.size() == 1);
  CHECK(orders[0].side == nt::Side::buy);
  // 99 hundredths of 1000 are 990, which pay for 8.25 at 120.
  CHECK(orders[0].quantity == nt::Decimal("8.25"));
  CHECK(step(run, "130", 110.0, "8.25", "10").empty());
}

TEST_CASE("it sells a balance floored to the step of the venue") {
  const auto orders = sold("2.0009");
  REQUIRE(orders.size() == 1);
  CHECK(orders[0].side == nt::Side::sell);
  CHECK(orders[0].quantity == nt::Decimal("2"));
}

TEST_CASE("it keeps what is too small for the venue to take") {
  // The smallest order is worth 5 EUR, which is 0.05 at a price of 100.
  CHECK(sold("0.05").size() == 1);
  CHECK(sold("0.049").empty());
}

TEST_CASE("it waits while an order still works at the broker") {
  testing::Run<Trend> run({pair}, venue);
  step(run, "100", 110.0, "0", "1000");
  CHECK(run.step({.candles = {{pair, {"120"}}},
                  .holdings = {{pair.quote, "1000"}},
                  .indicators = {{"trend", 110.0}},
                  .open_orders = {{.ticker = pair}}})
            .empty());
}

TEST_CASE("an instrument without rules trades to eight decimal places") {
  testing::Run<Trend> run({pair});
  step(run, "120", 110.0, "0.123456789", "0");
  const auto orders = step(run, "100", 110.0, "0.123456789", "0");
  REQUIRE(orders.size() == 1);
  CHECK(orders[0].quantity == nt::Decimal("0.12345678"));
}

TEST_CASE("a paused run goes on where it was") {
  testing::Run<Trend> paused({pair}, venue);
  step(paused, "100", 110.0, "0", "1000");
  testing::Run<Trend> resumed({pair}, venue);
  resumed.restore_state(paused.store_state());
  // The resumed run knows that the price was below, so this step is a crossing.
  CHECK(step(resumed, "120", 110.0, "0", "1000").size() == 1);
  CHECK_THROWS_AS(resumed.restore_state("above"), nt::Refusal);
}

TEST_CASE("a period outside its range is refused before the algorithm is made") {
  CHECK_THROWS_AS(testing::Run<Trend>({pair}, venue, {{"period", 1}}), nt::Refusal);
}

TEST_CASE("it takes one instrument and refuses two") {
  CHECK_THROWS_AS(testing::Run<Trend>({pair, testing::ticker("ETH", "EUR")}, venue), nt::Refusal);
}
