#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <thread>

#include <jewel/core/export.hpp>

namespace jewel {

/// Owns the thread affiliation of UI objects.
///
/// A dispatcher belongs to the thread that constructs it and registers itself
/// as that thread's current dispatcher. Scheduling (post/invoke/timers) lands
/// with S0.4; this milestone provides the affinity contract only.
class JEWEL_API Dispatcher {
public:
    Dispatcher() noexcept;
    ~Dispatcher();

    Dispatcher(const Dispatcher&) = delete;
    Dispatcher& operator=(const Dispatcher&) = delete;
    Dispatcher(Dispatcher&&) = delete;
    Dispatcher& operator=(Dispatcher&&) = delete;

    /// Current thread's dispatcher. Throws LogicError when there is none.
    static Dispatcher& current();

    /// Current thread's dispatcher, or nullptr when the thread has none.
    static Dispatcher* tryCurrent() noexcept;

    bool checkAccess() const noexcept;
    void verifyAccess() const;

    std::thread::id threadId() const noexcept;

private:
    std::thread::id threadId_;
};

} // namespace jewel
