// SPDX-FileCopyrightText: 2026 Sigmastone OÜ
// SPDX-License-Identifier: MIT-0

// Try an algorithm in a test, without Neurotrader.
//
// A test says what the algorithm sees at each step, the values of its indicators included, and
// looks at the orders that come back:
//
//   const nt::Ticker pair = testing::ticker("BTC", "EUR");
//   testing::Run<Trend> run({pair}, {{pair.id, {.quantity_step = nt::Decimal("0.001")}}});
//   run.step({.candles = {{pair, {"100"}}},
//             .holdings = {{pair.quote, "1000"}},
//             .indicators = {{"trend", 110.0}}});
//   const auto orders = run.step({.candles = {{pair, {"120"}}},
//                                 .holdings = {{pair.quote, "1000"}},
//                                 .indicators = {{"trend", 110.0}}});
//   REQUIRE(orders.size() == 1);
//   CHECK(orders[0].quantity == nt::Decimal("8.25"));
//
// Nothing is executed. The account is what the test says it is, at every step. Every amount is
// written as text. The algorithm is called as Neurotrader calls it: its parameters are checked
// against the definition, and its tickers are put in the order of its slots.

#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <doctest.h>
#include <neurotrader.hpp>

// So that a check that fails prints every digit of an amount.
template <> struct doctest::StringMaker<neurotrader::Decimal> {
  static doctest::String convert(const neurotrader::Decimal &value) {
    return neurotrader::to_string(value).c_str();
  }
};

namespace testing {

// An id made of a name. The same name always gives the same id.
inline neurotrader::Id id(std::string_view name) {
  neurotrader::abi::Id bytes{};
  std::uint64_t hash = 0xcbf29ce484222325ULL;
  for (std::size_t at = 0; at < name.size() + bytes.size(); ++at) {
    hash =
        (hash ^ (at < name.size() ? static_cast<unsigned char>(name[at]) : 0U)) * 0x100000001b3ULL;
    if (at >= name.size()) {
      bytes[at - name.size()] = static_cast<std::uint8_t>(hash >> 32U);
    }
  }
  return neurotrader::Id(bytes);
}

// A ticker of two assets named by their symbols: a crypto asset priced in a fiat one. For a slot
// that asks for something else, set the fields of what this returns.
inline neurotrader::Ticker ticker(const std::string &base, const std::string &quote) {
  return {.id = id("ticker " + base + quote),
          .symbol = base + quote,
          .base = id("asset " + base),
          .quote = id("asset " + quote),
          .market = "test",
          .base_class = neurotrader::AssetClass::crypto,
          .quote_class = neurotrader::AssetClass::fiat};
}

// A candle of one hour. A price that is left out is the close.
struct Bar {
  std::string close;
  std::string high = {};
  std::string low = {};
  std::string open = {};
  double volume = 1.0;
};

// What the account has of one asset. An amount alone is free.
struct Held {
  Held(const char *free, const char *frozen = "0") : free(free), frozen(frozen) {}
  Held(std::string free) : free(std::move(free)), frozen("0") {}
  std::string free;
  std::string frozen;
};

// An order that still works at the broker.
struct Working {
  neurotrader::Ticker ticker;
  neurotrader::Side side = neurotrader::Side::buy;
  std::string quantity = "1";
  neurotrader::OrderType order_type = {};
  neurotrader::Id id = testing::id("working order");
};

// What the algorithm sees at one step. A ticker without a candle is left out, and an indicator
// that is declared and left out is still warming up.
struct Seen {
  std::vector<std::pair<neurotrader::Ticker, Bar>> candles = {};
  std::vector<std::pair<neurotrader::Id, Held>> holdings = {};
  std::map<std::string, std::optional<double>> indicators = {};
  std::vector<Working> open_orders = {};
};

enum class Kind { submit, cancel, close };

// One thing the algorithm wanted done.
struct Order {
  Kind kind = Kind::submit;
  // For a submission.
  neurotrader::Id ticker;
  neurotrader::Side side = neurotrader::Side::buy;
  neurotrader::Decimal quantity{};
  neurotrader::OrderType order_type = {};
  // The order addressed, for a cancellation or a close.
  neurotrader::Id order_id;
};

// One run of the algorithm `A`, whose steps the test makes.
//
// Making it creates the algorithm and calls `validate` and `setup`. `parameters` are the values
// that differ from the defaults, such as `{{"period", 50}}`. What the algorithm refuses comes out
// as `neurotrader::Refusal`, and any other exception of its own as `std::runtime_error`.
template <class A> class Run {
public:
  explicit Run(const std::vector<neurotrader::Ticker> &tickers,
               const std::unordered_map<neurotrader::Id, neurotrader::InstrumentRules> &rules = {},
               neurotrader::Json parameters = nullptr)
      : program_(neurotrader::Program::of<A>(std::move(parameters))) {
    Json opened = Json::object();
    opened["protocol"] = Json::array({neurotrader::protocol_version});
    opened["seed"] = 1U;
    const Json declared = call("initialize", std::move(opened));
    if (declared.contains("indicators")) {
      collect(declared["indicators"], tickers);
    }
    Json given = Json::object();
    given["tickers"] = Json::array();
    for (const auto &ticker : tickers) {
      given["tickers"].push_back(written(ticker));
    }
    call("validate", given);
    given["rules"] = Json::object();
    for (const auto &[ticker, known] : rules) {
      given["rules"][ticker.to_string()] = written(known);
    }
    call("setup", std::move(given));
  }

  // Makes one step, and returns what the algorithm wants done.
  std::vector<Order> step(const Seen &seen) {
    Json params = Json::object();
    params["seq"] = ++number_;
    params["candles"] = Json::object();
    for (const auto &[ticker, bar] : seen.candles) {
      params["candles"][ticker.id.to_string()] = written(bar);
    }
    params["holdings"] = Json::object();
    for (const auto &[asset, held] : seen.holdings) {
      params["holdings"][asset.to_string()] = {{"free", held.free}, {"frozen", held.frozen}};
    }
    params["open_orders"] = Json::array();
    for (const auto &order : seen.open_orders) {
      params["open_orders"].push_back(written(order));
    }
    params["indicators"] = Json::object();
    for (const auto &series : series_) {
      params["indicators"][series] = nullptr;
    }
    for (const auto &[series, value] : seen.indicators) {
      if (!params["indicators"].contains(series)) {
        throw std::invalid_argument("the algorithm declares no series " + series);
      }
      params["indicators"][series] = value ? Json(*value) : Json();
    }
    params["account"] = {{"assets", "0"}, {"liabilities", "0"}, {"equity", "0"}};
    std::vector<Order> orders;
    const Json answer = call("step", std::move(params));
    for (const auto &action : answer.at("actions")) {
      orders.push_back(read(action));
    }
    return orders;
  }

  // What the algorithm's `store_state` returns.
  neurotrader::Json store_state() {
    const Json saved = call("store_state", Json::object()).at("state");
    return saved.is_object() && saved.contains("state") ? saved.at("state") : Json();
  }

  // Hands a state to the algorithm's `restore_state`.
  void restore_state(const neurotrader::Json &state) {
    Json params = Json::object();
    params["state"]["state"] = state;
    call("restore_state", std::move(params));
  }

private:
  using Json = neurotrader::Json;

  Json call(const char *method, Json params) {
    params["session"] = "test";
    Json message = Json::object();
    message["jsonrpc"] = "2.0";
    message["id"] = 1;
    message["method"] = method;
    message["params"] = std::move(params);
    Json reply = Json::parse(program_.answer(message.dump(), false).reply.value());
    if (reply.contains("error")) {
      const auto text = reply["error"]["message"].template get<std::string>();
      if (reply["error"]["code"] == neurotrader::rpc::refused) {
        throw neurotrader::Refusal(text);
      }
      throw std::runtime_error(std::string(method) + ": " + text);
    }
    return reply["result"];
  }

  // The names of the series that a declaration leads to.
  void collect(const Json &declaration, const std::vector<neurotrader::Ticker> &tickers) {
    static const std::map<std::string, std::vector<std::string>> outputs = {
        {"bollinger", {".upper", ".middle", ".lower"}},
        {"macd", {".macd", ".signal", ".histogram"}},
        {"donchian", {".upper", ".lower"}}};
    const Json &entries = declaration.is_array() ? declaration : declaration.at("indicators");
    for (const auto &entry : entries) {
      const auto name = entry.at("name").template get<std::string>();
      const auto found = outputs.find(entry.at("kind").template get<std::string>());
      const bool all = entry.contains("source") && entry["source"] == "all";
      for (const auto &output :
           found == outputs.end() ? std::vector<std::string>{""} : found->second) {
        if (!all) {
          series_.push_back(name + output);
          continue;
        }
        for (const auto &ticker : tickers) {
          series_.push_back(name + output + "@" + ticker.symbol);
        }
      }
    }
  }

  static const char *written(neurotrader::AssetClass asset_class) {
    switch (asset_class) {
    case neurotrader::AssetClass::fiat:
      return "fiat";
    case neurotrader::AssetClass::crypto:
      return "crypto";
    case neurotrader::AssetClass::stock:
      return "stock";
    case neurotrader::AssetClass::etf:
      return "etf";
    case neurotrader::AssetClass::fund:
      return "fund";
    }
    return "";
  }

  static Json written(const neurotrader::Ticker &ticker) {
    Json wire = {{"id", ticker.id.to_string()},
                 {"symbol", ticker.symbol},
                 {"base", ticker.base.to_string()},
                 {"quote", ticker.quote.to_string()},
                 {"market", ticker.market}};
    if (ticker.base_class) {
      wire["base_class"] = written(*ticker.base_class);
    }
    if (ticker.quote_class) {
      wire["quote_class"] = written(*ticker.quote_class);
    }
    return wire;
  }

  static Json written(const neurotrader::InstrumentRules &rules) {
    Json wire = Json::object();
    const auto put = [&wire](const char *name, const std::optional<neurotrader::Decimal> &value) {
      if (value) {
        wire[name] = neurotrader::to_string(*value);
      }
    };
    put("price_tick", rules.price_tick);
    if (rules.price_tick_below) {
      wire["price_tick_below"] = {{"below", neurotrader::to_string(rules.price_tick_below->below)},
                                  {"tick", neurotrader::to_string(rules.price_tick_below->tick)}};
    }
    put("price_min", rules.price_min);
    put("price_max", rules.price_max);
    put("quantity_step", rules.quantity_step);
    put("quantity_min", rules.quantity_min);
    put("quantity_max", rules.quantity_max);
    put("notional_min", rules.notional_min);
    put("notional_max", rules.notional_max);
    wire["notional_applies_to_market"] = rules.notional_applies_to_market;
    return wire;
  }

  static Json written(const Bar &bar) {
    const auto or_close = [&bar](const std::string &price) {
      return price.empty() ? bar.close : price;
    };
    return {{"open_time", "2026-01-01T00:00:00Z"},
            {"close_time", "2026-01-01T00:59:59.999Z"},
            {"open", or_close(bar.open)},
            {"high", or_close(bar.high)},
            {"low", or_close(bar.low)},
            {"close", bar.close},
            {"volume", bar.volume},
            {"quote_asset_volume", bar.volume},
            {"number_of_trades", 1U},
            {"taker_buy_base_asset_volume", bar.volume / 2},
            {"taker_buy_quote_asset_volume", bar.volume / 2}};
  }

  static Json written(const Working &order) {
    Json type = Json::object();
    const auto put = [&type](const char *name, const std::optional<neurotrader::Decimal> &price) {
      type[name] = neurotrader::to_string(price.value());
    };
    switch (order.order_type.kind) {
    case neurotrader::OrderKind::market:
      type["type"] = "market";
      break;
    case neurotrader::OrderKind::limit:
      type["type"] = "limit";
      put("price", order.order_type.limit_price);
      break;
    case neurotrader::OrderKind::stop_market:
      type["type"] = "stop_market";
      put("stop_price", order.order_type.trigger_price);
      break;
    case neurotrader::OrderKind::stop_limit:
      type["type"] = "stop_limit";
      put("stop_price", order.order_type.trigger_price);
      put("limit_price", order.order_type.limit_price);
      break;
    case neurotrader::OrderKind::take_profit:
      type["type"] = "take_profit";
      put("trigger_price", order.order_type.trigger_price);
      break;
    case neurotrader::OrderKind::stop_loss:
      type["type"] = "stop_loss";
      put("trigger_price", order.order_type.trigger_price);
      break;
    }
    return {{"id", order.id.to_string()},
            {"ticker", order.ticker.id.to_string()},
            {"side", order.side == neurotrader::Side::sell ? "sell" : "buy"},
            {"order_type", std::move(type)},
            {"quantity", order.quantity},
            {"status", "open"},
            {"time_in_force", {{"type", "good_till_canceled"}}},
            {"created_at", "2026-01-01T00:00:00Z"},
            {"updated_at", "2026-01-01T00:00:00Z"},
            {"filled", {{"quantity", "0"}, {"notional", "0"}, {"fees", "0"}}}};
  }

  static Order read(const Json &action) {
    const auto text = [](const Json &value) { return value.template get<std::string>(); };
    Order order;
    if (action.at("type") != "submit_order") {
      order.kind = action.at("type") == "cancel_order" ? Kind::cancel : Kind::close;
      order.order_id = neurotrader::Id::parse(text(action.at("order_id")));
      return order;
    }
    const Json &placed = action.at("order");
    order.ticker = neurotrader::Id::parse(text(placed.at("ticker")));
    order.side = placed.at("side") == "sell" ? neurotrader::Side::sell : neurotrader::Side::buy;
    order.quantity = neurotrader::Decimal(text(placed.at("quantity")).c_str());
    const Json &type = placed.at("order_type");
    const auto price = [&](const char *name) {
      return neurotrader::Decimal(text(type.at(name)).c_str());
    };
    const auto kind = text(type.at("type"));
    if (kind == "limit") {
      order.order_type = neurotrader::limit(price("price"));
    } else if (kind == "stop_market") {
      order.order_type = neurotrader::stop_market(price("stop_price"));
    } else if (kind == "stop_limit") {
      order.order_type = neurotrader::stop_limit(price("stop_price"), price("limit_price"));
    } else if (kind == "take_profit") {
      order.order_type = neurotrader::take_profit(price("trigger_price"));
    } else if (kind == "stop_loss") {
      order.order_type = neurotrader::stop_loss(price("trigger_price"));
    }
    return order;
  }

  neurotrader::Program program_;
  std::vector<std::string> series_;
  std::int64_t number_ = 0;
};

} // namespace testing
