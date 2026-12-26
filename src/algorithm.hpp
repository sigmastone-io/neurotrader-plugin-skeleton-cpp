// SPDX-FileCopyrightText: 2026 Sigmastone OÜ
// SPDX-License-Identifier: MIT-0

// The example algorithm: long while the price is above its moving average, and out of the market
// below it.
//
// The rule is simple on purpose, because this file is here to show the parts of an algorithm: a
// parameter with a range, a declared instrument, a declared indicator, an order sized by the
// rules of its instrument, and a piece of state that a paused run remembers. Change it into your
// own.

#pragma once

#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <neurotrader.hpp>

namespace nt = neurotrader;

class Trend : public nt::Algorithm {
public:
  // What Neurotrader's list of algorithms shows, and what a user can set.
  static nt::Definition definition() {
    return {
        // Neurotrader knows the algorithm by this id, in saved setups and in finished runs. Make
        // a UUID of your own for a new algorithm, and never change it afterwards.
        .id = "4b7e6a1c-2f3d-4c58-8e19-7a0d5b3c9f26",
        .name = "Trend",
        .description = "Buys when the price crosses above its moving average, and sells when it "
                       "crosses back below.",
        .categories = {nt::Category::technical_analysis},
        // Each parameter has a default and the range of values that are sensible to try.
        // Neurotrader checks what a user sets against the range before the constructor runs.
        .parameters = {nt::param("period", 20)
                           .range(2, 200)
                           .title("Period")
                           .describe("Window of the moving average, in candles")},
        // One instrument, which the algorithm reads and trades. A requirement goes on either
        // side: `.base(nt::AssetClass::crypto)` takes only a crypto asset.
        .slots = {nt::slot("traded")},
    };
  }

  explicit Trend(const nt::Parameters &parameters) : period_(parameters.get<int>("period")) {}

  // Neurotrader computes the average and hands its value to every step. Nothing here computes
  // one. The label is what a chart calls the line.
  std::vector<nt::Indicator> indicators() const override {
    return {nt::sma("trend", period_, {.label = "SMA " + std::to_string(period_)})};
  }

  // Called once before the first step. The tickers are in the order of the slots.
  void setup(std::span<const nt::Ticker> tickers) override {
    ticker_ = tickers.front();
    // What the venue allows in an order: the tick of a price, the step of a quantity and the
    // smallest order. Neurotrader holds an amount to eight decimal places where the venue
    // published no step, so that is the step an order is sized with then.
    sizes_ = rules(ticker_);
    if (!sizes_.quantity_step) {
      sizes_.quantity_step = nt::Decimal(1, -8);
    }
  }

  // One step in, and the orders the algorithm wants out.
  std::vector<nt::Action> step(const nt::Step &step) override {
    const auto candle = step.candle(ticker_);
    const auto average = step.indicator("trend");
    // No candle closed for the ticker at this step, or the average is still warming up.
    if (!candle || !average) {
      return {};
    }

    // The decision compares two statistics, so it reads the close as a double.
    const bool above = candle->close_f64 > *average;
    // Kept before anything else can return, so that a crossing is never seen twice.
    const std::optional<bool> before = std::exchange(above_, above);
    if (!before || *before == above) {
      return {};
    }
    // An order that still works at the broker has the money already. The open orders are
    // supplied because an algorithm knows what it asked for, and not what became of it.
    if (!step.open_orders().empty()) {
      log().debug("the price crossed while an order was working");
      return {};
    }

    // Each quantity is sized with the exact close, and is empty where the order would be
    // smaller than the venue takes.
    if (above) {
      const nt::Decimal cash = step.holding(ticker_.quote).free * committed;
      if (const auto quantity = sizes_.affordable(cash, candle->close)) {
        log().debug("the price crossed above its average, buying " + nt::to_string(*quantity));
        return {nt::buy(ticker_, *quantity)};
      }
    } else {
      // Out of the whole position. What is left under one step stays in the account.
      const nt::Decimal held = step.holding(ticker_.base).free;
      if (const auto quantity = sizes_.sellable(held, candle->close)) {
        log().debug("the price crossed below its average, selling " + nt::to_string(*quantity));
        return {nt::sell(ticker_, *quantity)};
      }
    }
    return {};
  }

  // What a paused run has to remember: which side of the average the price was on. Neurotrader
  // keeps the average and the open orders itself.
  nt::Json store_state() const override {
    nt::Json state = nt::Json::object();
    state["above"] = above_ ? nt::Json(*above_) : nt::Json();
    return state;
  }

  // A state that cannot be read is refused, so that a run never goes on half restored.
  void restore_state(const nt::Json &state) override {
    const auto above = state.find("above");
    if (above == state.end() || !(above->is_boolean() || above->is_null())) {
      throw nt::Refusal("the saved state of Trend is not one this version wrote");
    }
    above_ = above->is_null() ? std::nullopt : std::optional<bool>(above->get<bool>());
  }

private:
  // An order is sized from the close it was decided on and trades at the next open. This much
  // of the cash is spent and the rest is left over, because a purchase that the account cannot
  // pay in full is rejected. Written as 99 hundredths, so that it is exact.
  static inline const nt::Decimal committed{99, -2};

  int period_;
  nt::Ticker ticker_;
  nt::InstrumentRules sizes_;
  // Which side of the average the price was on. Empty until there is an average to compare
  // with.
  std::optional<bool> above_;
};
