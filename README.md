[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/robot-dot-win/cppwheels)

cppwheels
=========

1. Project Overview
-------------------

`cppwheels` is a header-and-source static utility library written against the
C++20 standard. It collects small, reusable infrastructure components that
repeatedly show up in micro and small projects, supplementing the C++ Standard
Library without pulling in heavyweight third-party dependencies such as Boost
or ICU. Platform-specific code is isolated behind feature-test macros and
conditional compilation, so the library stays portable across compilers and
operating systems.

All public symbols live in the `cppwheels` namespace (with a small number of
dedicated sub-namespaces); implementation details are hidden under
`cppwheels::detail`.

2. Directory Layout
-------------------

```
cppwheels/
├── CMakeLists.txt          # top-level build and install rules
├── cmake/                  # package config and version header templates
├── include/cppwheels/      # public headers
├── src/                    # translation units compiled into the static library
└── LICENSE                 # MIT license
```

3. Modules
----------

| Header | Scope |
| --- | --- |
| `strext.hpp` | String trimming, ASCII case conversion and case-insensitive comparison (`ascii_iequals`), splitting (`splits`, `splitsv`), delimiter caching (`splitiv`), replacement (`replall`), password generation and validation |
| `strjoin.hpp` | Lazy, zero-copy joining of string containers, dispatching to `std::views::join_with` when available |
| `utf8ext.hpp` | UTF-8/16/32 conversion, UTF-8 validation and BOM handling, Windows wide/ANSI code page bridges |
| `algext.hpp` | Generic container algorithms: membership, difference (`subContainer`), union, and node-based transfer (`mvtoContainer`) |
| `base64.hpp` | Constexpr Base64 encoding and decoding tables and routines |
| `cfgfile.hpp` | INI/CFG-style configuration parsing and writing with section/key access |
| `chronoext.hpp` | Clock helpers, date/time string formatting, timeout (`TTimeout`) and `TimeoutManager` |
| `htmlescape.hpp` | Context-aware escaping for HTML text, attributes, JavaScript, and CSS |
| `httptools.hpp` | URL percent-encoding and decoding helpers |
| `httpurl.hpp` | URL parsing and query string handling |
| `ip4.hpp` | IPv4 address and CIDR network (`ip4`, `ip4net`) arithmetic |
| `ltuuid.hpp` | RFC 4122 UUID v4 generation and parsing, with `std::format` support |
| `mimenodes.hpp` | Zero-copy structural MIME parser (RFC 5322/2045/2046) with a node tree and header helpers |
| `procext.hpp` | Cross-platform subprocess execution and line-by-line output processing |
| `qpcodec.hpp` | Stateless Quoted-Printable body codec (RFC 2045) and header Q-encoding payload codec (RFC 2047), locale-independent |
| `version.hpp` | Compile-time version information (generated at build time) |

4. Quick Start
--------------

Include a public header with its qualified path and use the `cppwheels`
namespace:

```cpp
#include <cppwheels/ip4.hpp>
#include <cppwheels/strext.hpp>

cppwheels::ip4 address("192.168.1.1");
const auto tokens = cppwheels::splits("a, b, c", ',',
                                      cppwheels::split_option::trim);

// Locale-independent, UTF-8 safe ASCII comparison and case conversion.
if (cppwheels::ascii_iequals("Content-Type", "content-type")) {
    const std::string lower = cppwheels::ascii_lower("HELLO"); // "hello"
}
```

5. CMake Integration
--------------------

The build exports a `cppwheels::cppwheels` target and installs package config
files, so consumers can use `find_package`:

```cmake
find_package(cppwheels REQUIRED)
target_link_libraries(my_app PRIVATE cppwheels::cppwheels)
```

Embedding the source tree directly is also supported:

```cmake
add_subdirectory(cppwheels)
target_link_libraries(my_app PRIVATE cppwheels::cppwheels)
```

6. Building
-----------

A C++20 compiler and CMake are required. Configure and build with any
supported generator, for example Ninja:

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

The static library can also be installed, which places the headers under
`include/cppwheels/` and the package config files under
`lib/cmake/cppwheels/`:

```sh
cmake --install build --prefix /desired/prefix
```

7. License
----------

The project is licensed under the MIT License. See [LICENSE](LICENSE) for the
full text.
