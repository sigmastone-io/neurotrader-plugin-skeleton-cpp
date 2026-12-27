# Contributing to the Neurotrader plugin skeleton for C++

This page says how you can take part in the development of the skeleton. At present that means
issues. We read every issue, and we do not yet merge pull requests from outside Sigmastone. The
page also records the rules that every change to this repository follows and the checks that a
change must pass. The last section says what belongs in the skeleton and what does not.

The page is about the skeleton itself. It says nothing about the plugin that you build from a copy
of the skeleton. That plugin is your own work, and none of these rules apply to it.

## Issues

An issue is the way to propose a change. Open one at
<https://github.com/sigmastone-io/neurotrader-plugin-skeleton-cpp/issues> when the skeleton does
not build, when the example algorithm does something that its comments do not say, or when the
README leaves a question open.

For a defect, we need enough to see the problem ourselves. Name the commit of the skeleton, your
compiler and its version, the version of CMake and your operating system, and say what you
expected and what happened instead. If the plugin builds but Neurotrader refuses it, add the
version of Neurotrader and the message that it shows.

Many problems that show in the skeleton belong to the SDK that it is built with. If you are not
sure which of the two is at fault, open the issue here, and we move it.

Do not report a security problem in an issue, because an issue is public before a fix exists.
[SECURITY.md](SECURITY.md) describes how to report one in private. A question about the
application itself goes to support@sigmastone.io.

## Pull requests

We do not merge pull requests from outside Sigmastone at present, because the terms on which we
take code from other authors are not decided yet. The workflows of this repository also start only
on a push to it, so a pull request from a fork gets no checks. If you have found the cause of a
defect, or you know how a change should look, describe it in an issue. We then make the change
ourselves and name the issue in the commit. This section will change when the terms are decided.

## Rules of a change

The rules of this section hold for every change that we make. They will hold for contributions
from outside once pull requests are open.

A change is made on a branch that starts from `dev`, and it reaches `dev` through a pull request.
`dev` is the default branch and the only one that lasts.

The first line of a commit message says what the commit does, as a sentence without a full stop.
A message is written in ASCII. It therefore uses the hyphen and straight quotes, and no
typographic dashes. Each commit has one author and is signed off with `git commit -s`, which adds
a `Signed-off-by` line with the name and the address of the author. A commit carries no
`Co-Authored-By` line.

Every source file starts with two SPDX lines, which name Sigmastone OÜ as the holder of the
copyright and MIT-0 as the licence. A new file gets the same two lines.

## Checks

A change must build the plugin without a warning and pass the tests. The README describes both
builds, and the following commands are the same ones with warnings treated as errors. Run them in
the folder of the repository.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DNEUROTRADER_SDK_WARNINGS_AS_ERRORS=ON
cmake --build build --config Release

cmake -S . -B build-tests -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPROJECT_TESTS=ON
cmake --build build-tests --config RelWithDebInfo
ctest --test-dir build-tests -C RelWithDebInfo --output-on-failure
```

The first configuration downloads the sources of the SDK, so it needs a connection to the
internet. To build with a checkout of the SDK in place of the download, add
`-DNEUROTRADER_SDK_DIR=<folder of the SDK>` to both `cmake -S` commands.

The workflow `.github/workflows/ci.yml` runs these commands for every push to this repository, on
Linux, on Windows and on macOS.

## Code style

The sources are formatted by clang-format 22 in the LLVM style, with lines of up to 100 columns
(`.clang-format`). Functions, variables and namespaces are written in `snake_case`, and types in
`PascalCase`. The comments of the example are part of what the skeleton is for. They tell a reader
who has never written a plugin why each part is there, in complete sentences. A change to the
example keeps its comments true.

## Scope

The skeleton is the smallest complete plugin. It holds one example algorithm that shows every part
of an algorithm once, the tests of that example, and a helper for tests. A second example or a
further dependency makes the starting point larger for every author, and a proposal to add one
will usually be declined.

The **New Algorithm** dialog of Neurotrader creates a C++ project with the same files as this
repository. The two are kept alike, so a change to the example here is made in Neurotrader as
well and waits for a release of Neurotrader. For the same reason `CMakeLists.txt` names one
version of the SDK, and that version moves only together with a release.
