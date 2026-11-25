/**
 * @file capture_backend.hh
 * @brief A scoped capture of the logger's messages, for tests
 *
 * @details
 * While a @ref failsafe::logger::backends::scoped_log_capture is alive, every message goes
 * to it instead of the backend in place; when it ends, exactly that backend comes back. So a
 * test can check what was logged, at which level and from where, without printing it, and
 * without losing a backend an application installed (reset_backend() would install the
 * default cerr backend instead).
 *
 * @code
 * #include <failsafe/logger/backend/capture_backend.hh>
 *
 * failsafe::logger::backends::scoped_log_capture logs;
 * run_the_code_under_test();
 * CHECK(logs.count("is undefined") == 1);
 * CHECK(logs.count_at(LOGGER_LEVEL_ERROR) == 1);
 * @endcode
 */
#pragma once

#include <failsafe/logger.hh>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace failsafe::logger::backends {
    /**
     * @brief One message taken by a @ref scoped_log_capture
     */
    struct log_record {
        int level;              ///< Log level (LOGGER_LEVEL_*)
        std::string category;   ///< Log category
        std::string file;       ///< Source file, as the LOG_* macro saw it
        int line;               ///< Source line
        std::string message;    ///< The message, as a backend would receive it
        std::thread::id thread; ///< The thread that logged it
    };

    /**
     * @brief While alive, the logger's messages are recorded here instead of going to the
     *        backend in place; ending it puts that backend back.
     *
     * The level filter and the enabled flag are left as they are, so a capture sees what
     * would be logged now; the constructor taking a level forces one while the capture lives
     * and puts the previous one back at the end. Messages removed at compile time
     * (LOGGER_MIN_LEVEL) never reach it.
     *
     * Captures nest, and end in the reverse order of their creation, each putting back the
     * backend that was in place when it began. Recording and the queries are thread-safe;
     * beginning and ending one are too (exchange_backend()), and a message another thread is
     * logging as the capture ends is still recorded safely, into storage the capture shares
     * with its backend. Neither copyable nor movable.
     */
    class scoped_log_capture {
        public:
            /// Capture at the level in force.
            scoped_log_capture() {
                install(std::nullopt);
            }

            /// Capture with @p min_level forced while alive; the previous level comes back at the end.
            explicit scoped_log_capture(int min_level) {
                install(min_level);
            }

            ~scoped_log_capture() {
                exchange_backend(std::move(m_previous));
                if (m_previous_level) {
                    set_min_level(*m_previous_level);
                }
            }

            scoped_log_capture(const scoped_log_capture&) = delete;
            scoped_log_capture& operator=(const scoped_log_capture&) = delete;
            scoped_log_capture(scoped_log_capture&&) = delete;
            scoped_log_capture& operator=(scoped_log_capture&&) = delete;

            /// The number of messages recorded.
            [[nodiscard]] std::size_t count() const {
                std::lock_guard <std::mutex> lock(m_store->mutex);
                return m_store->records.size();
            }

            /// The number of messages that contain @p needle.
            [[nodiscard]] std::size_t count(std::string_view needle) const {
                std::lock_guard <std::mutex> lock(m_store->mutex);
                return static_cast <std::size_t>(std::count_if(
                    m_store->records.begin(), m_store->records.end(),
                    [needle](const log_record& r) { return r.message.find(needle) != std::string::npos; }));
            }

            /// The number of messages logged at @p level (LOGGER_LEVEL_*).
            [[nodiscard]] std::size_t count_at(int level) const {
                std::lock_guard <std::mutex> lock(m_store->mutex);
                return static_cast <std::size_t>(std::count_if(
                    m_store->records.begin(), m_store->records.end(),
                    [level](const log_record& r) { return r.level == level; }));
            }

            /// Does any message contain @p needle?
            [[nodiscard]] bool contains(std::string_view needle) const {
                return count(needle) != 0;
            }

            /// The messages recorded, oldest first: a copy, taken under the lock.
            [[nodiscard]] std::vector <log_record> records() const {
                std::lock_guard <std::mutex> lock(m_store->mutex);
                return m_store->records;
            }

            /// Forget the messages recorded so far.
            void clear() {
                std::lock_guard <std::mutex> lock(m_store->mutex);
                m_store->records.clear();
            }

        private:
            // Shared with the installed backend, so a message logged as the capture ends
            // still has somewhere to go.
            struct store {
                std::mutex mutex;
                std::vector <log_record> records;
            };

            void install(std::optional <int> min_level) {
                m_store = std::make_shared <store>();
                if (min_level) {
                    m_previous_level = get_config().min_level.load();
                    set_min_level(*min_level);
                }
                m_previous = exchange_backend(std::make_shared <const LoggerBackend>(
                    [s = m_store](int level, const char* category, const char* file, int line,
                                  const std::string& message) {
                        std::lock_guard <std::mutex> lock(s->mutex);
                        s->records.push_back({level, category != nullptr ? category : "",
                                              file != nullptr ? file : "", line, message,
                                              std::this_thread::get_id()});
                    }));
            }

            std::shared_ptr <store> m_store;
            std::shared_ptr <const LoggerBackend> m_previous;
            std::optional <int> m_previous_level;
    };
} // namespace failsafe::logger::backends
