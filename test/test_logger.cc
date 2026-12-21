//
// Unit tests for the failsafe logger
//

// Set minimum log level to TRACE for testing
#define LOGGER_MIN_LEVEL 0

#include <doctest/doctest.h>
#include <failsafe/logger.hh>
#include <failsafe/logger/backend/capture_backend.hh>
#include <failsafe/detail/string_utils.hh>
#include <failsafe/type_name.hh>
#include <algorithm>
#include <sstream>
#include <thread>
#include <vector>
#include <chrono>
#include <filesystem>
#include <map>
#include <atomic>
#include <mutex>

using namespace failsafe;
using namespace failsafe::detail;
using namespace std::chrono_literals;

enum class logger_test_state { ready, failed };

using failsafe::logger::backends::log_record;
using failsafe::logger::backends::scoped_log_capture;

// Is there a message equal to @p msg (scoped_log_capture::contains() finds a part of one)?
static bool has_message(const scoped_log_capture& capture, const std::string& msg) {
    const auto records = capture.records();
    return std::any_of(records.begin(), records.end(),
                       [&msg](const log_record& r) { return r.message == msg; });
}

// Test fixture: every message captured, logging enabled at every level; the backend, the
// level and the enabled flag in place before come back at the end.
class LoggerTestFixture {
    public:
        LoggerTestFixture()
            : original_enabled_(failsafe::logger::get_config().enabled.load()) {
            failsafe::logger::set_enabled(true);
        }

        ~LoggerTestFixture() {
            failsafe::logger::set_enabled(original_enabled_);
        }

        scoped_log_capture& backend() { return capture_; }

    private:
        bool original_enabled_;
        scoped_log_capture capture_{LOGGER_LEVEL_TRACE};
};

TEST_SUITE("Logger") {
    TEST_CASE("Basic log level macros") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        SUBCASE("LOG_TRACE") {
            LOG_TRACE("Test trace message");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].level == LOGGER_LEVEL_TRACE);
            CHECK(backend.records()[0].message == "Test trace message");
            CHECK(backend.records()[0].category == "Application");
        }

        SUBCASE("LOG_DEBUG") {
            LOG_DEBUG("Test debug message");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].level == LOGGER_LEVEL_DEBUG);
            CHECK(backend.records()[0].message == "Test debug message");
        }

        SUBCASE("LOG_INFO") {
            LOG_INFO("Test info message");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].level == LOGGER_LEVEL_INFO);
            CHECK(backend.records()[0].message == "Test info message");
        }

        SUBCASE("LOG_WARN") {
            LOG_WARN("Test warning message");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].level == LOGGER_LEVEL_WARN);
            CHECK(backend.records()[0].message == "Test warning message");
        }

        SUBCASE("LOG_ERROR") {
            LOG_ERROR("Test error message");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].level == LOGGER_LEVEL_ERROR);
            CHECK(backend.records()[0].message == "Test error message");
        }

        SUBCASE("LOG_FATAL") {
            LOG_FATAL("Test fatal message");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].level == LOGGER_LEVEL_FATAL);
            CHECK(backend.records()[0].message == "Test fatal message");
        }
    }

    TEST_CASE("Variadic message building") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        SUBCASE("Multiple arguments") {
            LOG_INFO("Value: ", 42, ", Name: ", "test", ", Flag: ", true);
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Value:  42 , Name:  test , Flag:  true");
        }

        SUBCASE("Compile-time type names") {
            LOG_INFO("Types:", failsafe::type_name_v<int>, failsafe::type_name<bool>{});
            REQUIRE(backend.count() == 1);
            CHECK(backend.records()[0].message == "Types: int bool");
        }

        SUBCASE("Formatting with hex/oct/bin") {
            LOG_INFO("Hex: ", hex(255), ", Oct: ", oct(64), ", Bin: ", bin(15));
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Hex:  0xff , Oct:  0100 , Bin:  0b1111");
        }

        SUBCASE("Container formatting") {
            std::vector <int> vec{1, 2, 3};
            LOG_INFO("Vector: ", container(vec));
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Vector:  [1, 2, 3]");
        }

        SUBCASE("Enum formatting") {
            LOG_INFO("State:", logger_test_state::failed, static_cast<logger_test_state>(99));
            REQUIRE(backend.count() == 1);
#if defined(FAILSAFE_USE_MAGIC_ENUM) && FAILSAFE_USE_MAGIC_ENUM
            CHECK(backend.records()[0].message == "State: failed 99");
#else
            CHECK(backend.records()[0].message == "State: (logger_test_state:1) (logger_test_state:99)");
#endif
        }

        SUBCASE("Nullptr handling") {
            int* ptr = nullptr;
            LOG_INFO("Pointer: ", ptr);
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Pointer:  nullptr");
        }
    }

    TEST_CASE("Runtime logging and level filtering") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        SUBCASE("LOG_RUNTIME with different levels") {
            LOG_RUNTIME(LOGGER_LEVEL_TRACE, "Trace via runtime");
            LOG_RUNTIME(LOGGER_LEVEL_DEBUG, "Debug via runtime");
            LOG_RUNTIME(LOGGER_LEVEL_INFO, "Info via runtime");
            LOG_RUNTIME(LOGGER_LEVEL_WARN, "Warn via runtime");
            LOG_RUNTIME(LOGGER_LEVEL_ERROR, "Error via runtime");
            LOG_RUNTIME(LOGGER_LEVEL_FATAL, "Fatal via runtime");

            CHECK(backend.count() == 6);
            CHECK(has_message(backend, "Trace via runtime"));
            CHECK(has_message(backend, "Fatal via runtime"));
        }

        SUBCASE("Level filtering") {
            logger::set_min_level(LOGGER_LEVEL_WARN);

            LOG_TRACE("Should not appear");
            LOG_DEBUG("Should not appear");
            LOG_INFO("Should not appear");
            LOG_WARN("Should appear");
            LOG_ERROR("Should appear");

            CHECK(backend.count() == 2);
            CHECK(!has_message(backend, "Should not appear"));
            CHECK(has_message(backend, "Should appear"));
        }

        SUBCASE("Runtime level checking") {
            logger::set_min_level(LOGGER_LEVEL_INFO);

            CHECK(!logger::is_level_enabled(LOGGER_LEVEL_TRACE));
            CHECK(!logger::is_level_enabled(LOGGER_LEVEL_DEBUG));
            CHECK(logger::is_level_enabled(LOGGER_LEVEL_INFO));
            CHECK(logger::is_level_enabled(LOGGER_LEVEL_WARN));
            CHECK(logger::is_level_enabled(LOGGER_LEVEL_ERROR));
            CHECK(logger::is_level_enabled(LOGGER_LEVEL_FATAL));
        }

        SUBCASE("Disable/enable logging") {
            logger::set_enabled(false);
            LOG_INFO("Should not appear when disabled");
            CHECK(backend.count() == 0);

            logger::set_enabled(true);
            LOG_INFO("Should appear when enabled");
            CHECK(backend.count() == 1);
        }
    }

    TEST_CASE("Category-based logging") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        SUBCASE("Basic category logging") {
            LOG_CAT_INFO("network", "Network message");
            LOG_CAT_ERROR("database", "Database error");

            CHECK(backend.count() == 2);
            CHECK(backend.records()[0].category == "network");
            CHECK(backend.records()[0].message == "Network message");
            CHECK(backend.records()[1].category == "database");
            CHECK(backend.records()[1].message == "Database error");
        }

        SUBCASE("All levels with categories") {
            LOG_CAT_TRACE("cat1", "Trace msg");
            LOG_CAT_DEBUG("cat2", "Debug msg");
            LOG_CAT_INFO("cat3", "Info msg");
            LOG_CAT_WARN("cat4", "Warn msg");
            LOG_CAT_ERROR("cat5", "Error msg");
            LOG_CAT_FATAL("cat6", "Fatal msg");

            CHECK(backend.count() == 6);
            for (size_t i = 0; i < 6; ++i) {
                CHECK(backend.records()[i].category == "cat" + std::to_string(i + 1));
            }
        }

        SUBCASE("Runtime category logging") {
            LOG_CAT_RUNTIME(LOGGER_LEVEL_INFO, "runtime_cat", "Runtime category message");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].category == "runtime_cat");
            CHECK(backend.records()[0].level == LOGGER_LEVEL_INFO);
        }
    }

    TEST_CASE("Conditional logging") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        SUBCASE("LOG_IF with true condition") {
            bool condition = true;
            LOG_IF(condition, LOGGER_LEVEL_INFO, "Conditional message - true");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Conditional message - true");
        }

        SUBCASE("LOG_IF with false condition") {
            bool condition = false;
            LOG_IF(condition, LOGGER_LEVEL_INFO, "Should not appear");
            CHECK(backend.count() == 0);
        }

        SUBCASE("LOG_CAT_IF") {
            bool true_cond = true;
            bool false_cond = false;
            LOG_CAT_IF(true_cond, LOGGER_LEVEL_WARN, "math", "2 is greater than 1");
            LOG_CAT_IF(false_cond, LOGGER_LEVEL_WARN, "math", "Should not appear");

            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].category == "math");
            CHECK(backend.records()[0].message == "2 is greater than 1");
        }

        SUBCASE("Complex condition expressions") {
            int x = 5, y = 10;
            LOG_IF(x < y && y > 0, LOGGER_LEVEL_DEBUG, "Complex condition: x=", x, ", y=", y);
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Complex condition: x= 5 , y= 10");
        }
    }

    TEST_CASE("Backend switching") {
        LoggerTestFixture fixture;
        auto& original_backend = fixture.backend();

        SUBCASE("Switch to new backend") {
            LOG_INFO("Message to original backend");
            CHECK(original_backend.count() == 1);

            auto received = std::make_shared <std::vector <std::string>>();
            logger::set_backend([received](int, const char*, const char*, int, const std::string& message) {
                received->push_back(message);
            });

            LOG_INFO("Message to new backend");
            CHECK(original_backend.count() == 1); // Still 1
            REQUIRE(received->size() == 1);
            CHECK((*received)[0] == "Message to new backend");
        }

        SUBCASE("Reset to default backend") {
            LOG_INFO("Before reset");
            CHECK(original_backend.count() == 1);

            logger::reset_backend();
            LOG_INFO("After reset"); // Goes to default cerr backend

            CHECK(original_backend.count() == 1); // No new messages
        }

        SUBCASE("Null backend handling") {
            logger::set_backend(nullptr);
            LOG_INFO("Message with null backend"); // Should not crash
            // Can't verify output as it goes to default backend
        }
    }

    TEST_CASE("File and line information") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        int line = __LINE__ + 1;
        LOG_INFO("Test message");

        CHECK(backend.count() == 1);
        CHECK(backend.records()[0].file.find("test_logger.cc") != std::string::npos);
        CHECK(backend.records()[0].line == line);
    }

    TEST_CASE("Thread safety") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        static constexpr int num_threads = 4;
        static constexpr int messages_per_thread = 100;
        std::vector <std::thread> threads;
        std::atomic <int> start_flag{0};

        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([t, &start_flag]() {
                // Wait for all threads to be ready
                start_flag.fetch_add(1);
                while (start_flag.load() < num_threads) {
                    std::this_thread::yield();
                }

                // Log messages
                for (int i = 0; i < messages_per_thread; ++i) {
                    LOG_INFO("Thread ", t, " message ", i);
                }
            });
        }

        // Join all threads
        for (auto& thread : threads) {
            thread.join();
        }

        // Verify all messages were logged
        CHECK(backend.count() == num_threads * messages_per_thread);

        // Verify each thread logged the correct number of messages
        std::map <std::thread::id, int> thread_counts;
        for (const auto& entry : backend.records()) {
            thread_counts[entry.thread]++;
        }

        CHECK(thread_counts.size() == num_threads);
        for (const auto& [tid, count] : thread_counts) {
            CHECK(count == messages_per_thread);
        }
    }

    TEST_CASE("Special types logging") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        SUBCASE("Chrono durations") {
            auto duration = 42ms;
            LOG_INFO("Duration: ", duration);
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Duration:  42ms");
        }

        SUBCASE("std::optional") {
            std::optional <int> opt_with_value = 42;
            std::optional <int> opt_empty;

            LOG_INFO("Optional with value: ", opt_with_value);
            LOG_INFO("Empty optional: ", opt_empty);

            CHECK(backend.count() == 2);
            CHECK(backend.records()[0].message == "Optional with value:  42");
            CHECK(backend.records()[1].message == "Empty optional:  nullopt");
        }

        SUBCASE("Filesystem paths") {
            std::filesystem::path path("/tmp/test.txt");
            LOG_INFO("Path: ", path);
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Path:  /tmp/test.txt");
        }
    }

    TEST_CASE("Error conditions") {
        LoggerTestFixture fixture;
        auto& backend = fixture.backend();

        SUBCASE("Empty messages") {
            LOG_INFO("");
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message.empty());
        }

        SUBCASE("Very long messages") {
            std::string long_str(1000, 'x');
            LOG_INFO("Long: ", long_str);
            CHECK(backend.count() == 1);
            CHECK(backend.records()[0].message == "Long:  " + long_str);
        }
    }

    TEST_CASE("Default cerr backend") {
        // Save original state
        auto original_level = logger::get_config().min_level.load();
        auto original_enabled = logger::get_config().enabled.load();
        
        // Test that default backend works
        logger::reset_backend();
        logger::set_enabled(true);
        logger::set_min_level(LOGGER_LEVEL_TRACE);

        // Capture cerr output
        std::stringstream captured;
        std::streambuf* old_cerr = std::cerr.rdbuf(captured.rdbuf());

        LOG_ERROR("Test error to cerr");

        // Restore cerr
        std::cerr.rdbuf(old_cerr);

        std::string output = captured.str();
        CHECK(!output.empty());
        CHECK(output.find("Test error to cerr") != std::string::npos);
        
        // Restore original state
        logger::set_min_level(original_level);
        logger::set_enabled(original_enabled);
    }
}

TEST_SUITE("Logger backend swaps") {
    TEST_CASE("set_backend while other threads log: every message reaches exactly one backend") {
        LoggerTestFixture fixture;

        static constexpr int num_threads = 4;
        static constexpr int messages_per_thread = 2000;
        auto delivered = std::make_shared <std::atomic <int>>(0);
        std::atomic <int> running{num_threads};

        std::vector <std::thread> threads;
        for (int t = 0; t < num_threads; ++t) {
            threads.emplace_back([&running] {
                for (int i = 0; i < messages_per_thread; ++i) {
                    LOG_INFO("swap test ", i);
                }
                running.fetch_sub(1);
            });
        }
        // Replace the backend over and over while they log: each one, and the string it
        // owns, dies as soon as it is replaced, unless a message still runs in it.
        while (running.load() > 0) {
            auto tag = std::make_shared <std::string>("swap test backend");
            logger::set_backend([delivered, tag](int, const char*, const char*, int, const std::string& message) {
                if (!tag->empty() && message.rfind("swap test ", 0) == 0) {
                    delivered->fetch_add(1);
                }
            });
        }
        for (auto& thread : threads) {
            thread.join();
        }
        CHECK(delivered->load() + static_cast <int>(fixture.backend().count("swap test ")) ==
              num_threads * messages_per_thread);
    }
}

TEST_SUITE("scoped_log_capture") {
    TEST_CASE("it puts back exactly the backend it replaced, not the default one") {
        LoggerTestFixture fixture;
        auto received = std::make_shared <std::vector <std::string>>();
        logger::set_backend([received](int, const char*, const char*, int, const std::string& message) {
            received->push_back(message);
        });

        {
            scoped_log_capture capture;
            LOG_INFO("to the capture");
            CHECK(capture.count() == 1);
            CHECK(received->empty());
        }
        LOG_INFO("to the backend from before");
        REQUIRE(received->size() == 1);
        CHECK((*received)[0] == "to the backend from before");
        CHECK(fixture.backend().count() == 0);
    }

    TEST_CASE("captures nest: each takes what is logged while it is the newest") {
        LoggerTestFixture fixture;
        scoped_log_capture outer;
        {
            scoped_log_capture inner;
            LOG_INFO("inner");
            CHECK(inner.count() == 1);
            CHECK(outer.count() == 0);
        }
        LOG_INFO("outer");
        CHECK(outer.count() == 1);
        CHECK(outer.contains("outer"));
        CHECK(fixture.backend().count() == 0);
    }

    TEST_CASE("the level is left alone, or forced while alive and put back") {
        LoggerTestFixture fixture;
        logger::set_min_level(LOGGER_LEVEL_WARN);
        {
            scoped_log_capture capture;
            LOG_INFO("filtered out");
            LOG_WARN("kept");
            CHECK(capture.count() == 1);
            CHECK(logger::get_config().min_level.load() == LOGGER_LEVEL_WARN);
        }
        {
            scoped_log_capture capture(LOGGER_LEVEL_DEBUG);
            CHECK(logger::get_config().min_level.load() == LOGGER_LEVEL_DEBUG);
            LOG_DEBUG("seen while forced");
            CHECK(capture.count() == 1);
        }
        CHECK(logger::get_config().min_level.load() == LOGGER_LEVEL_WARN);
    }

    TEST_CASE("records and queries") {
        LoggerTestFixture fixture;
        scoped_log_capture capture;
        const int line = __LINE__ + 1;
        LOG_ERROR("action ", 3, " is undefined");
        LOG_CAT_WARN("input", "action ", 4, " is undefined");
        LOG_INFO("something else");

        CHECK(capture.count() == 3);
        CHECK(capture.count("is undefined") == 2);
        CHECK(capture.count("not logged") == 0);
        CHECK(capture.contains("something"));
        CHECK(capture.count_at(LOGGER_LEVEL_ERROR) == 1);
        CHECK(capture.count_at(LOGGER_LEVEL_WARN) == 1);

        const auto records = capture.records();
        REQUIRE(records.size() == 3);
        CHECK(records[0].level == LOGGER_LEVEL_ERROR);
        CHECK(records[0].line == line);
        CHECK(records[0].file.find("test_logger.cc") != std::string::npos);
        CHECK(records[0].thread == std::this_thread::get_id());
        CHECK(records[1].category == "input");

        capture.clear();
        CHECK(capture.count() == 0);
        LOG_INFO("after clear");
        CHECK(capture.count() == 1);
    }
}
