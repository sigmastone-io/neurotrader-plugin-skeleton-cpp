# Neurotrader plugin skeleton for C++

This repository is a starting point for a trading algorithm that you write in C++ and run in
Neurotrader. Neurotrader is a desktop application that tests trading algorithms on historical
market data and runs them on a live market. An algorithm that does not come with the application is
added to it as a plugin, which is a library that Neurotrader loads. The repository holds one
complete plugin: an example algorithm, tests for it, and the build file that turns it into the
library.

The example works as it is. Copy the repository, build it and add the result to Neurotrader to see
the whole path once. Then replace the trading rule of the example with your own. The **New
Algorithm** dialog of Neurotrader creates a project with these same files and gives the example
your algorithm's name, so you need this repository only when you want to start outside the
application.

To copy the repository, open its page on GitHub, select **Code** and then **Download ZIP**, and
unpack the archive into a folder of your own. If you use Git, you can clone the repository
instead:

```
git clone https://github.com/sigmastone-io/neurotrader-plugin-skeleton-cpp my-plugin
```

This page describes the files of the project, the tools that a build needs, and the commands that
build and test the plugin. It then explains how to add the plugin to Neurotrader and what the two
plugin modes, isolated and integrated, mean for a plugin in C++. The last sections show how to
change the example into your own algorithm, and they list the rules that neither the compiler nor
Neurotrader can check for you.

## Files of the project

| File | Purpose |
|---|---|
| `src/algorithm.hpp` | The example algorithm, a class named `Trend`. This is the file you change. |
| `src/plugin.cpp` | The one line that publishes the class to Neurotrader. |
| `tests/test_algorithm.cpp` | Tests of the decisions that the example makes. |
| `tests/testing.hpp` | A helper for tests. It feeds an algorithm the candles, balances and indicator values of a step and returns the orders that the algorithm asks for. |
| `CMakeLists.txt` | The build file. It names the plugin and the version of the SDK. |

The algorithm is written with the Neurotrader SDK for C++, a library that is compiled into the
plugin. You do not install the SDK. CMake downloads its sources when it first configures the
project, so the first build needs a connection to the internet.

## Required tools

A build needs a compiler for C++20 and CMake 3.22 or later. The tests are compiled with
AddressSanitizer, a tool of the compiler that reports a read or a write outside the memory of an
object. The table shows what to install on each system.

| System | Tools |
|---|---|
| Windows | Visual Studio 2022 or later, or the Build Tools for Visual Studio, with the workload **Desktop development with C++** and its components **C++ CMake tools for Windows** and **C++ AddressSanitizer**. |
| Linux | g++ 11 or later, CMake, and Make or Ninja. On Ubuntu and Debian, install the packages `g++`, `cmake` and `make`. On Fedora, install `gcc-c++`, `cmake`, `make`, `libstdc++-static` and `libasan`. |
| macOS | The Command Line Tools for Xcode, which `xcode-select --install` installs, and CMake. |

On Windows, Visual Studio does not put its compiler and its CMake on the path. Run the commands of
the next section in the window **Developer PowerShell for VS**, which Visual Studio adds to the
Start menu, or open the folder in Visual Studio.

On macOS, CMake is not part of the Command Line Tools. Install it with Homebrew, by the command
`brew install cmake`, or download it from <https://cmake.org/download/>. The application from that
page does not put the command `cmake` on the path. Its menu **Tools** has the entry **How to
Install For Command Line Use**, which shows how to do that.

A project that the **New Algorithm** dialog created does not need these steps. Neurotrader looks
for the tools on your computer and offers to install the ones that are missing.

## Build and tests

The following two commands build the plugin.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The plugin is one file at the top of the folder `build`. The file is named
`neurotrader-plugin-skeleton.dll` on Windows, `neurotrader-plugin-skeleton.so` on Linux and
`neurotrader-plugin-skeleton.dylib` on macOS. It contains the SDK and the C++ runtime, so it loads
on a computer that has no compiler. A plugin is built for one system, however. A file that you
built on Windows runs only in Neurotrader on Windows, on the same kind of processor.

The tests are a program of their own, and they have a build folder of their own because they are
compiled with AddressSanitizer and the plugin is not. The following three commands build the tests
and run them.

```
cmake -S . -B build-tests -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPROJECT_TESTS=ON
cmake --build build-tests --config RelWithDebInfo
ctest --test-dir build-tests -C RelWithDebInfo --output-on-failure
```

The tests use doctest, a test framework that is a single header. CMake downloads the header into
the build folder and compares it with a checksum. The SDK and this header are the only downloads
of a build. A test needs no running Neurotrader and no market data. It states what the algorithm
sees at a step and checks the orders that come back, as in this test of the example:

```cpp
TEST_CASE("it buys a crossing once, with what it commits of the cash") {
  testing::Run<Trend> run({pair}, venue);
  step(run, "100", 110.0, "0", "1000");
  const auto orders = step(run, "120", 110.0, "0", "1000");
  REQUIRE(orders.size() == 1);
  CHECK(orders[0].side == nt::Side::buy);
  // 99 hundredths of 1000 are 990, which pay for 8.25 at 120.
  CHECK(orders[0].quantity == nt::Decimal("8.25"));
}
```

The two calls of `step` describe two candles. The first candle closes at 100, below an average of
110. The second candle closes at 120, above the average, and the account holds 1000 EUR. The test
then checks that the algorithm asks for exactly one purchase of 8.25 BTC.

## The plugin in Neurotrader

Neurotrader offers two ways of adding the plugin, and both are on its **Algorithms** page.

**Link Project** suits the time while you are still changing the code. You enter the folder of the
project and select the project type **C++**. Neurotrader then builds the project with the two
build commands above and loads the library. After a change to the code, you select **Build** in
Neurotrader, and the new build replaces the old one. The build runs on the computer of the
Neurotrader engine and under the account that the engine runs as, so the tools of the previous
section must be installed for that account. On Windows, the build needs no Developer PowerShell:
Neurotrader finds the CMake of Visual Studio itself, and that CMake finds the compiler.

**Import Algorithm** suits a finished build. You build the plugin yourself and select the library
file in the dialog. Neurotrader checks the file, keeps a copy of it and loads it.

In both cases, the example appears as the algorithm **Trend** in the group **Your algorithms**, and
you can use it in a simulation.

### Isolated and integrated mode

Both dialogs ask for a **Mode**. The mode decides where the plugin runs, and with that, what a
fault in the plugin can do. A fault is a mistake in the code that ends the program, such as a
crash, or a mistake that never lets a step end, such as an endless loop.

In **Isolated** mode, which is the default, every run gets a process of its own for the plugins
that it uses. A fault ends that run and nothing else. The application, the engine and all other
runs continue. In **Integrated** mode, the plugin runs inside the engine. A fault then stops the
engine, and with the engine every run that is in progress, whether that run uses the plugin or not.
If one of those runs trades real funds, its position and its orders stay at the broker, and nothing
manages them until you act.

| | Isolated | Integrated |
|---|---|---|
| A crash ends | The run that uses the plugin | The engine and every run in it |
| A step that never ends | Is ended after 30 seconds, together with its run | Blocks its run until the engine restarts |
| Starting other programs | Refused | Allowed |
| Results of a run | The same in both modes | The same in both modes |

The choice matters more for a plugin in C++ than for a plugin in most other languages. C++ does
not check that a read or a write stays inside the memory of an object. A read past the end of a
`std::vector`, or the use of a pointer to an object that no longer exists, compiles without a
warning. Such a mistake can crash the program at once, or it can do nothing for a thousand steps
and then crash. The SDK catches every C++ exception that your algorithm throws, but a crash of this
kind is not an exception, and nothing can catch it.

Keep the plugin isolated unless it needs something that the isolated mode refuses. Speed is rarely
a reason to change the mode, because an isolated step takes only about a millionth of a second
longer. The isolated mode limits the damage of a mistake. It is no protection against a plugin
that was written to do harm, because an isolated plugin can still read files and use the network.
Add only plugins that you wrote yourself or whose source you trust.

## Your own algorithm

The example buys when the price of an instrument closes above its moving average, and it sells the
position when the price closes below the average again. The rule is simple on purpose. The file
`src/algorithm.hpp` is there to show every part of an algorithm once, and the comments in it explain
each part. Change the project in the following order.

First, give the project a name. The name in the line `project(neurotrader-plugin-skeleton ...)` of
`CMakeLists.txt` is the name of the library file, and Neurotrader files the plugin under that name.
Two plugins with the same name cannot be in Neurotrader at the same time.

Second, give the algorithm an id, a name and a description. The function `definition()` returns
them. The id is a UUID that you create once and never change. Neurotrader stores the id in every
saved setup and in every finished run, so an algorithm with a new id is a new algorithm to it.
The command `uuidgen` creates a UUID on Linux and macOS, and `[guid]::NewGuid()` creates one in
PowerShell.

Third, declare what the algorithm needs. The definition lists the parameters, each with a default
and with the range of values that are sensible to try. Neurotrader shows the parameters in a form
and can try a whole range of values in one sweep. The definition also lists the slots. A slot
stands for one instrument that the user chooses when setting up a simulation, such as BTC/EUR, and
the example has one slot with the name `traded`. The function `indicators()` lists the indicators,
such as the moving average of the example. Neurotrader computes every indicator and hands its
value to each step, so your code contains no arithmetic for an average.

Fourth, write the rule in `step`. Neurotrader calls `step` each time a candle closes. The function
reads the candle, the balances of the account, the orders that are still open and the values of
the indicators, and it returns the orders that the algorithm wants to place. A value of an
indicator is empty while the indicator is still warming up. The moving average over 20 candles, for
example, has no value during the first 19 candles.

Finally, write the tests of your own rule in `tests/test_algorithm.cpp`, in the same way as the
tests of the example.

The example uses only a part of the SDK. The SDK also has orders that wait for a price, groups of
orders in which a take profit and a stop loss are alternatives, schedules that follow the calendar,
and orders with leverage. The README of the SDK describes each of them.

### Prices and quantities

A price, a quantity and a balance have the type `nt::Decimal`, which holds a decimal number
exactly. The type `double` cannot do that. It cannot hold most decimal fractions, so a quantity
that went through arithmetic in `double` is slightly beside the values that the broker accepts, and
the broker refuses the order. An indicator is a statistic, and it is a `double`. A candle therefore
gives its closing price in both types, and the example uses both:

```cpp
// The decision compares two statistics, so it reads the close as a double.
const bool above = candle->close_f64 > *average;
// The quantity is sized with the exact close.
const auto quantity = sizes_.affordable(cash, candle->close);
```

A broker accepts an order only if its price is a multiple of a tick, its quantity is a multiple of
a step, and the order is not smaller than a minimum. These are the rules of the instrument. The
function `rules(ticker)` returns them from `setup` on, and the object that it returns sizes an
order by them.

| Purpose | Call |
|---|---|
| The largest quantity that an amount of cash pays for | `affordable(cash, price)` |
| The part of a balance that one order can sell | `sellable(balance, price)` |
| A quantity rounded down to the step | `floor_quantity(quantity)` |
| A computed value as a price on the tick | `price(value, nt::Rounding::down)` |

`affordable` and `sellable` return an empty value when the order would be smaller than the broker
accepts. The example then places no order. Always round a quantity down. A quantity that was
rounded up can cost more than the cash it was computed from.

### State of a paused run

A user can pause a run and resume it later, even after a restart of Neurotrader. Neurotrader then
creates the algorithm again and restores what it remembered. It keeps the indicators and the open
orders itself. Everything else that your algorithm carries from one step to the next must be
returned by `store_state` and read back by `restore_state`. The example carries one value, which
is the side of the average that the price was on at the last step. A resumed run that forgot this
value would miss a crossing or trade one twice. The last test of the example shows how to test
this.

### Messages in the log

`log()` writes a message to the log of the run, at one of the levels `error`, `warn`, `info`,
`debug` and `trace`. The example logs each crossing at the level `debug`:

```cpp
log().debug("the price crossed above its average, buying " + nt::to_string(*quantity));
```

### Several algorithms in one plugin

A plugin can publish more than one algorithm. Write each algorithm as a class of its own and name
all of the classes in `src/plugin.cpp`:

```cpp
NEUROTRADER_EXPORT_ALGORITHMS(Trend, Breakout);
```

The algorithms appear in Neurotrader as separate rows. They are loaded, built and removed together,
because they share one library.

## Rules that nothing checks

The compiler and Neurotrader cannot check the following four rules. A plugin that breaks one of
them still builds and loads, and the mistake shows up later as a result that you cannot explain.

**Take random numbers only from `random()`.** Neurotrader gives every run a seed and records it, so
that a run can be repeated with exactly the same result. The generator that `random()` returns
starts from that seed. A value from `std::random_device` or from the clock is different in every
run, and the run can then never be repeated.

**Read the time from the candle.** The time of a step is the time of its candle, which lies in the
past during a simulation. An algorithm that reads the clock of the computer decides differently in
a simulation than on a live market.

**Keep the data of an algorithm in its object.** One simulation can run several copies of your
algorithm at the same time, for example in a parameter sweep. A `static` variable or a global
variable is shared by all copies in one process, and the copies overwrite the values of one
another. A member of the class belongs to one copy, and Neurotrader never calls one copy from two
threads at once.

**Refuse with `nt::Refusal`.** When the algorithm cannot work with what it was given, for example
with two parameters that contradict each other, throw `nt::Refusal` with a message that tells the
user what to change. Neurotrader shows the message. It treats every other exception as a defect of
the algorithm, reports it and ends the run.

## SDK version

The file `CMakeLists.txt` names one release of the SDK with two lines: the address of the archive
of the release, and the checksum of that archive. CMake downloads the archive into the build
folder, compares it with the checksum, and compiles the SDK together with your plugin. The skeleton
names the release 0.1.0-beta.6.

A release of the SDK has the version of the release of Neurotrader that it is made for, so the SDK
0.1.0-beta.6 is for Neurotrader 0.1.0-beta.6. Neurotrader loads a plugin only if the plugin was
built for the version of the plugin interface that Neurotrader itself uses, and this version can
change from one release to the next. When you update Neurotrader, move your project to the release
of the SDK with the same version. To do so, replace the lines `URL` and `URL_HASH` in
`CMakeLists.txt` with the lines that the
[page of that release](https://github.com/sigmastone-io/neurotrader-sdk-cpp/releases) states, and
build the plugin again. If the compiler then reports errors in your code, the notes of the release
say what changed in the SDK.

You can also build with sources of the SDK that are on your computer, for example to try a change
to the SDK. Pass `-DNEUROTRADER_SDK_DIR=` with the folder of those sources when you configure the
build, and CMake downloads nothing for the SDK.

## Related repositories and help

The skeleton is built with
[neurotrader-sdk-cpp](https://github.com/sigmastone-io/neurotrader-sdk-cpp), the Neurotrader SDK
for C++. The README of the SDK is the reference for everything that the example uses, and it also
describes the second form of an algorithm, a program of its own that Neurotrader reaches over the
network. For an algorithm in Rust, start from
[neurotrader-plugin-skeleton](https://github.com/sigmastone-io/neurotrader-plugin-skeleton).

The documentation of Neurotrader is at <https://docs.neurotrader.sigmastone.io>. Its guide
[Plugin upload](https://docs.neurotrader.sigmastone.io/guides/plugin-upload/) describes the
**Algorithms** page of the application, where a plugin is added, built and removed.

If you find a defect in the skeleton, open an issue at
<https://github.com/sigmastone-io/neurotrader-plugin-skeleton-cpp/issues>. A question about the
application itself goes to support@sigmastone.io. Do not report a security problem in an issue,
because an issue is public. [SECURITY.md](.github/SECURITY.md) describes how to report one in
private. [CONTRIBUTING.md](.github/CONTRIBUTING.md) says how to propose a change. At present we
take proposals as issues, and we do not yet merge pull requests from outside Sigmastone. These
files and the [code of conduct](.github/CODE_OF_CONDUCT.md) are in the folder `.github`, which
describes this repository and is not part of a plugin. Delete the folder in your copy.

## Licence

The skeleton is licensed under the [MIT No Attribution License](LICENSE) (MIT-0). You may copy it,
change it and license the plugin that you build from it in any way you choose, and you do not have
to keep a notice. The two SPDX lines at the top of each file state the licence of this repository,
so replace them with your own. The SDK that the plugin is compiled with has a licence of its own,
the Mozilla Public License 2.0.
