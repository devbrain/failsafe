# Failsafe

[![CI](https://github.com/devbrain/failsafe/actions/workflows/ci.yml/badge.svg)](https://github.com/devbrain/failsafe/actions/workflows/ci.yml)
[![C++17](https://img.shields.io/badge/C%2B%2B-17/20-blue.svg)](https://en.wikipedia.org/wiki/C%2B%2B17)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](include/failsafe)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)

Failsafe is a modern C++ header-only library providing robust error handling and logging capabilities with a focus on developer experience, performance, and flexibility.

## Features

- **Zero-overhead abstractions** - Features can be completely compiled out
- **Thread-safe logging** with compile-time level filtering
- **Policy-based enforcement** mechanism inspired by Andrei Alexandrescu
- **Flexible exception system** with debug trap modes
- **Portable source location** handling (C++20, builtins, or macros)
- **Compile-time type names** for diagnostics, without RTTI
- **Multiple logger backends** (stderr, SDL, POCO, gRPC/Abseil, and a scoped capture for tests)
- **Unified expected type** - Seamless std::expected (C++23) with tl::expected fallback
- **Header-only** - No linking required
- **C++17/20 compatible** - Works with both standards

## Quick Start

```cpp
#include <failsafe/logger.hh>
#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

int main() {
    // Logging
    LOG_INFO("App", "Starting application");
    LOG_ERROR_IF(error_occurred, "Network", "Connection failed:", error_code);
    
    // Enforcement
    auto ptr = ENFORCE(malloc(size), "Memory allocation failed");
    auto file = ENFORCE(fopen(path, "r"), "Cannot open file:", path);
    
    // Exceptions
    THROW_IF(ptr == nullptr, std::runtime_error, "Null pointer detected");
    
    return 0;
}
```

## Installation

Failsafe is header-only. Simply copy the `include/failsafe` directory to your project or use CMake:

### CMake Integration

```cmake
# Using FetchContent (recommended)
include(FetchContent)
FetchContent_Declare(
    failsafe
    GIT_REPOSITORY https://github.com/devbrain/failsafe.git
    GIT_TAG main
)
FetchContent_MakeAvailable(failsafe)

target_link_libraries(your_target PRIVATE failsafe::failsafe)
```

Or clone and use as a subdirectory:

```bash
git clone https://github.com/yourusername/failsafe.git
```

```cmake
add_subdirectory(failsafe)
target_link_libraries(your_target PRIVATE failsafe::failsafe)
```

## Core Components

### Logger

Thread-safe logging with multiple levels and compile-time filtering:

```cpp
// Basic logging
LOG_INFO("MyApp", "User logged in:", username);
LOG_ERROR("Database", "Query failed:", query, "error:", error_msg);

// Conditional logging
LOG_DEBUG_IF(verbose, "Parser", "Token:", token, "at position:", pos);

// Category-based logging
LOG_WARN("Network", "Retry attempt:", attempt, "of", max_retries);
```

#### Automatic Lazy Evaluation

All logging macros use lazy evaluation by default - expensive operations are only executed if the log level is enabled:

```cpp
// This expensive operation is ONLY called if DEBUG is enabled
LOG_DEBUG("Result:", expensive_operation());

// Works with all log levels
LOG_INFO("Stats:", calculate_statistics(big_data));
LOG_ERROR("Diagnostics:", generate_error_report());

// Category-based logging is also lazy
LOG_CAT_DEBUG("Database", "Query result:", execute_complex_query());
```

Performance example:
```cpp
// With DEBUG disabled, expensive_calculation() is never called!
for (int i = 0; i < 1000000; ++i) {
    LOG_DEBUG("Iteration:", i, "Result:", expensive_calculation(i));
}
```

This means:
- No need to wrap expensive operations in `if (log_level >= DEBUG)` checks
- No performance penalty for detailed logging in production
- Clean, readable code without manual optimization

Configure the logger:

```cpp
// Set minimum level
logger::set_min_level(LOGGER_LEVEL_INFO);

// Use custom backend
logger::set_backend(make_cerr_backend(true, true, true));  // timestamp, thread_id, colors

// Set category-specific levels
logger::set_category_level("Database", LOGGER_LEVEL_DEBUG);
```

### Enforce

Policy-based enforcement that returns the validated value:

```cpp
// Basic enforcement
auto ptr = ENFORCE(get_pointer());  // Throws on null

// With custom message
auto result = ENFORCE(api_call(), "API call failed with code:", error_code);

// Comparison enforcement
auto index = ENFORCE_IN_RANGE(idx, 0, size-1, "Index out of bounds");
auto positive = ENFORCE_GT(value, 0, "Value must be positive");

// Custom exception type
auto data = ENFORCE_THROW(load_data(), std::invalid_argument);
```

All `ENFORCE_*` macros accept optional message arguments after their required
operands, including `ENFORCE_THROW(expr, ExceptionType, message...)` and
`DEBUG_ENFORCE(expr, message...)`. Calls without a message keep their default
diagnostics. The message's arguments are evaluated only when the check fails, after
the checked operation, so a message may name what only a failure has:

```cpp
ENFORCE(result.has_value(), "loading failed:", result.error());  // error() runs on failure only
```

The macros wrap the message in a lambda that captures by reference. So a message
form is written in a function body (or a default member initializer), not at
namespace scope, and before C++20 a message cannot name a structured binding.
`DEBUG_ENFORCE` evaluates neither the check nor its message in release builds.

The result remains an enforcer with `.get()` and implicit value conversion; it
takes no message of its own, so `ENFORCE(expr)("message")` does not compile. The
portable C++17 macro dispatcher supports up to 64 arguments per invocation,
including the checked operands; parenthesize operands containing unprotected
commas, such as template arguments.

#### Optionals and smart pointers

`ENFORCE`, `ENFORCE_THROW` and `ENFORCE_TRAP` also check `std::optional`,
`std::unique_ptr` and `std::shared_ptr`:

```cpp
ENFORCE(slot.texture, "no texture in slot", id);   // fails when the optional is empty
ENFORCE(table[idx], "slot", idx, "is free");        // fails when the pointer is null
const texture& t = ENFORCE(slot.texture).get();    // the optional's value
```

- An empty optional fails with "Optional must have a value", a null pointer with
  "Pointer must not be null", unless a message is given.
- A named argument is checked in place: it is neither copied nor moved. Move-only
  optionals and `unique_ptr`s work, and a `shared_ptr`'s use count is untouched.
- `.get()` returns the optional's value, as for `expected`, and the pointer itself
  for a smart pointer, as for a raw pointer. It throws at once if the check failed.
- A temporary argument is moved into the enforcer, so `.get()` on it refers into the
  enforcer: use it within the same expression, or copy it out.

### Exception

Enhanced exception throwing with automatic source location and exception chaining:

```cpp
// Basic throwing
THROW(std::runtime_error, "Operation failed:", operation, "code:", code);

// Conditional throwing
THROW_IF(fd < 0, std::system_error, "Cannot open file:", filename);
THROW_UNLESS(is_valid(), std::logic_error, "Invalid state");

// Debug helpers
TRAP_IF(critical_error, "Critical error in module:", module_name);
DEBUG_TRAP_RELEASE_THROW(std::runtime_error, "Should not reach here");
```

#### Automatic Exception Chaining

When THROW is used inside a catch block, it automatically chains exceptions:

```cpp
void read_config() {
    THROW(std::runtime_error, "File not found");
}

void load_settings() {
    try {
        read_config();
    } catch (...) {
        // Automatically chains with caught exception!
        THROW(std::runtime_error, "Failed to load settings");
    }
}

void initialize() {
    try {
        load_settings();
    } catch (...) {
        THROW(std::runtime_error, "Initialization failed");
    }
}

// Usage
try {
    initialize();
} catch (const std::exception& e) {
    std::cerr << failsafe::exception::get_nested_trace(e);
    // Output:
    // → Initialization failed [at app.cc:25]
    //   → Failed to load settings [at app.cc:18]
    //     → File not found [at app.cc:10]
}
```

This works seamlessly with ENFORCE as well:

```cpp
try {
    auto ptr = ENFORCE(allocate_memory(), "Allocation failed");
} catch (...) {
    // ENFORCE errors are automatically chained too!
    THROW(std::runtime_error, "Resource acquisition failed");
}
```

### String Utilities

Advanced string formatting with type-safe message building:

```cpp
using namespace failsafe::detail;

// Automatic formatting for various types
auto msg = build_message("Count:", 42, "Time:", 100ms, "Path:", fs::path("/tmp"));

// Special formatters
auto hex_msg = build_message("Address:", hex(0xDEADBEEF), "Flags:", bin(0b10101));
auto upper = build_message("Status:", uppercase("active"));

// Container formatting
std::vector<int> data = {1, 2, 3, 4, 5};
auto limited = build_message("Data:", container(data, 3));  // "[1, 2, 3, ...]"
```

### Compile-time Type Names

`<failsafe/type_name.hh>` provides the type-name facility used in BSW, adapted from
[Adam Badura's type_name library](https://github.com/adambadura/type_name).
It works independently of magic_enum and requires no additional dependency.

```cpp
#include <failsafe/type_name.hh>
#include <failsafe/logger.hh>
#include <failsafe/enforce.hh>

static_assert(failsafe::type_name_v<int> == "int");
static_assert(failsafe::type_name<int>::value == "int");

template<typename T>
void process(const T& value) {
    LOG_DEBUG("Processing type:", failsafe::type_name_v<T>);
    ENFORCE(is_valid(value), "Invalid value of type:", failsafe::type_name_v<T>);
}

// The type-name object is also streamable.
LOG_INFO("Type:", failsafe::type_name<int>{}); // "Type: int"
```

Names are `constexpr std::string_view` values backed by static storage. They
preserve `const`, `volatile`, references, pointers, and array extents; no object or
RTTI is needed. Use `type_name_v<decltype(value)>` to describe a variable's
declared type, or `type_name_v<decltype((value))>` to include its reference category.
The view is not necessarily null-terminated; stream it or respect its length.

GCC, Clang (including clang-cl), and MSVC supply the type spellings, so whitespace,
aliases, and standard-library names can differ between toolchains. These are
static type names, not the dynamic type of a polymorphic object.

`failsafe::type_hash_v<T>` also preserves BSW's compile-time CRC32 hash of the name.
Hashes can collide and change with compiler spelling: use them for diagnostics,
not persistent identifiers or guaranteed type identity. The names and hashes are
also available through `<failsafe/failsafe.hh>`.

## Configuration

### Optional Enum Names

Enable [magic_enum](https://github.com/Neargye/magic_enum) to print enum names in
`build_message`, `ENFORCE`, exception messages, and logs:

```bash
cmake -S . -B build -DNEUTRINO_FAILSAFE_USE_MAGIC_ENUM=ON
```

In a parent CMake project, set the option before fetching or adding Failsafe:

```cmake
set(NEUTRINO_FAILSAFE_USE_MAGIC_ENUM ON CACHE BOOL "")
include(${NEUTRINO_CMAKE_DIR}/deps/failsafe.cmake)
neutrino_fetch_failsafe()
target_link_libraries(myapp PRIVATE neutrino::failsafe)
```

The option defaults to **OFF**: no magic_enum dependency is fetched or included.
In this mode, enums print as `(type_name:number)` using Failsafe's compile-time
type names:

```cpp
enum class draw_style { normal, italic };
auto style = failsafe::build_message(draw_style::normal); // "(draw_style:0)"
```

Namespace qualification is preserved, for example `(graphics::draw_style:0)`.
MSVC's leading `enum ` keyword is omitted. Character-sized underlying types print
as numbers, and negative and unknown values use the same format.

When enabled, the CMake target propagates the dependency and
`FAILSAFE_USE_MAGIC_ENUM=1` to consumers:

```cpp
#include <failsafe/message.hh>
#include <failsafe/enforce.hh>

enum class State { idle, running, failed };

auto message = failsafe::build_message("State:", State::running); // "State: running"
auto unknown = failsafe::build_message(static_cast<State>(99));  // "99"
ENFORCE(false, "Unexpected state:", State::failed);
```

Both scoped and unscoped enums are supported, including enums inside containers,
optionals, variants, and tuples. Failsafe's enum formatting takes precedence over
an enum's `operator<<` in both modes. With magic_enum enabled, values without a
reflected name print as their underlying integer, including character-sized
underlying types.

magic_enum normally reflects values from **-128 to 127**. For other values,
configure `magic_enum::customize::enum_range<YourEnum>` before formatting that
enum; see the upstream [range and alias limitations](https://github.com/Neargye/magic_enum/blob/v0.9.8/doc/limitations.md).
Unnamed bitmask combinations also use the numeric fallback.

Without CMake, provide magic_enum's include directory and define
`FAILSAFE_USE_MAGIC_ENUM=1` before including Failsafe. Keep this setting and any
magic_enum customizations consistent across translation units.

### Compile-time Options

Define these before including failsafe headers:

```cpp
// Set minimum log level (completely removes lower levels at compile time)
// Default is LOGGER_LEVEL_TRACE (all levels enabled)
#define LOGGER_MIN_LEVEL LOGGER_LEVEL_INFO  // For production builds

// Set default exception type
#define FAILSAFE_DEFAULT_EXCEPTION MyCustomException

// Configure debug trap behavior
#define FAILSAFE_TRAP_MODE 2  // 0: normal, 1: trap+throw, 2: trap only

// Configure source location format
#define FAILSAFE_LOCATION_FORMAT_STYLE 1  // Various styles available
#define FAILSAFE_LOCATION_PATH_STYLE 1    // 0: full, 1: filename, 2: relative

// Disable thread safety (for single-threaded apps)
#define LOGGER_THREAD_SAFE 0
```

### Runtime Configuration

```cpp
// Logger configuration
logger::set_min_level(LOGGER_LEVEL_DEBUG);
logger::set_backend(my_custom_backend);
logger::set_category_level("Critical", LOGGER_LEVEL_TRACE);

// Custom backend example
auto my_backend = [](int level, const char* category, 
                     const char* file, int line,
                     const std::string& message) {
    // Your implementation
};
```

## Logger Backends

### Cerr Backend (Built-in)

```cpp
// Full featured
auto backend = make_cerr_backend(
    true,   // show timestamp
    true,   // show thread ID  
    true    // use ANSI colors
);
logger::set_backend(backend);
```

### POCO Integration

```cpp
#include <failsafe/logger/backend/poco_backend.hh>

// Configure POCO logging first
Poco::AutoPtr<Poco::ConsoleChannel> console(new Poco::ConsoleChannel);
Poco::Logger::root().setChannel(console);

// Use POCO backend
logger::set_backend(make_poco_backend());
```

### gRPC/Abseil Integration

```cpp
#include <failsafe/logger/backend/grpc_logger.hh>

// Initialize
logger::grpc::init_grpc_logging();
logger::grpc::sync_grpc_verbosity();

// All gRPC logs now go through failsafe logger
```

### Capturing Messages in Tests

```cpp
#include <failsafe/logger/backend/capture_backend.hh>

{
    failsafe::logger::backends::scoped_log_capture logs;   // the level in force is kept
    run_the_code_under_test();
    CHECK(logs.count("is undefined") == 1);                 // messages containing the text
    CHECK(logs.count_at(LOGGER_LEVEL_ERROR) == 1);
    auto records = logs.records();                          // level, category, file, line, message, thread
}   // the backend in place before comes back: not the default one
```

`scoped_log_capture(LOGGER_LEVEL_DEBUG)` forces a level while it lives and puts the previous
one back. Captures nest, ending in reverse order.

### Changing the Backend While Other Threads Log

`set_backend()`, `reset_backend()` and `exchange_backend()` are thread-safe: each message
calls the backend through a reference of its own, so a backend that is replaced stays alive
until the calls already running in it return. `exchange_backend()` returns the backend it
replaced, so code can put exactly that one back.

## Advanced Usage

### Custom Predicates for Enforce

```cpp
// Define custom predicate
struct is_even {
    bool check(int value) const { return value % 2 == 0; }
    const char* description() const { return "Value must be even"; }
};

// Use it
auto value = enforce<int, is_even>(get_number(), {}, "number", __FILE__, __LINE__);
```

### Debug Mode Integration

```cpp
// Use debug-only enforcement
DEBUG_ENFORCE(internal_invariant());

// Different behavior for debug/release
#ifdef NDEBUG
    #define VERIFY(expr) (expr)
#else
    #define VERIFY(expr) ENFORCE(expr)
#endif
```

### Performance Considerations

- Log statements below `LOGGER_MIN_LEVEL` are completely removed at compile time
- Disabled features have zero runtime cost
- Thread safety can be disabled for single-threaded applications
- Header-only design allows full optimization

## Examples

See the [examples](examples/) directory for complete examples:

- [basic_usage.cpp](examples/basic_usage.cpp) - Getting started
- [custom_backend.cpp](examples/custom_backend.cpp) - Implementing a custom logger backend
- [error_handling.cpp](examples/error_handling.cpp) - Comprehensive error handling patterns
- [string_formatting.cpp](examples/string_formatting.cpp) - Advanced string formatting

## Testing

```bash
mkdir build && cd build
cmake ..
cmake --build .
ctest
```

## Documentation

Generate documentation with Doxygen:

```bash
doxygen Doxyfile
# Open docs/html/index.html
```

## Requirements

- C++17 or C++20 compiler
- CMake 3.14+ (for building tests/examples)
- Optional: POCO C++ Libraries (for POCO backend)
- Optional: gRPC/Abseil (for gRPC backend)

## Compiler Support

- GCC 7+
- Clang 5+
- MSVC 2017+

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request. For major changes, please open an issue first to discuss what you would like to change.

## License

This project is licensed under the Apache License 2.0 - see the [LICENSE](LICENSE) file for details.

## Acknowledgments

- Enforcement mechanism inspired by Andrei Alexandrescu's "Enforcements" article
- Debug trap implementation based on psnip/debug-trap
- Modern C++ design patterns and best practices

## Related Projects

- [spdlog](https://github.com/gabime/spdlog) - Fast C++ logging library
- [fmt](https://github.com/fmtlib/fmt) - Modern formatting library
- [expected](https://github.com/TartanLlama/expected) - C++11/14/17 std::expected implementation
