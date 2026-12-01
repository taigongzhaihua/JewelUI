#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <concepts>
#include <memory>
#include <utility>
#include <vector>

#include <jewel/core/detail/dependency.hpp>

namespace jewel::detail {

class DependencySink;

/// A value source whose reads can be tracked by Computed.
class DependencySource {
public:
    DependencySource() = default;
    DependencySource(const DependencySource&) = delete;
    DependencySource& operator=(const DependencySource&) = delete;
    virtual ~DependencySource() = default;

    virtual void addDependent(const std::weak_ptr<DependencySink>& sink) = 0;
    virtual void removeDependent(const std::weak_ptr<DependencySink>& sink) = 0;
};

/// Notified when a tracked source changes. Implemented by Computed.
class DependencySink {
public:
    DependencySink() = default;
    DependencySink(const DependencySink&) = delete;
    DependencySink& operator=(const DependencySink&) = delete;
    virtual ~DependencySink() = default;

    virtual void onDependencyChanged() noexcept = 0;
};

/// Compares with operator== when T provides one; otherwise values count as
/// always different, so every write notifies.
template <class T>
constexpr bool valuesEqual(const T& lhs, const T& rhs) {
    if constexpr (requires {
                      { lhs == rhs } -> std::convertible_to<bool>;
                  }) {
        return static_cast<bool>(lhs == rhs);
    } else {
        return false;
    }
}

/// True when both weak handles refer to the same object.
template <class T, class U>
bool sameOwner(const std::weak_ptr<T>& lhs, const std::weak_ptr<U>& rhs) noexcept {
    return !lhs.owner_before(rhs) && !rhs.owner_before(lhs);
}

/// Records the sources read during one Computed evaluation on this thread.
class DependencyTracker {
public:
    void record(const std::weak_ptr<DependencySource>& source) {
        if (source.expired()) {
            return;
        }
        for (const std::weak_ptr<DependencySource>& existing : sources_) {
            if (sameOwner(existing, source)) {
                return;
            }
        }
        sources_.push_back(source);
    }

    std::vector<std::weak_ptr<DependencySource>> take() noexcept { return std::move(sources_); }

private:
    std::vector<std::weak_ptr<DependencySource>> sources_;
};

inline DependencyTracker*& trackerSlot() noexcept {
    thread_local DependencyTracker* slot = nullptr;
    return slot;
}

inline DependencyTracker* activeTracker() noexcept {
    return trackerSlot();
}

inline void recordDependency(const std::weak_ptr<DependencySource>& source) {
    if (DependencyTracker* tracker = activeTracker()) {
        tracker->record(source);
    }
}

/// Installs a tracker for the current scope so reads register dependencies.
class ScopedDependencyTracker {
public:
    explicit ScopedDependencyTracker(DependencyTracker& tracker) noexcept
        : previous_(trackerSlot()) {
        trackerSlot() = &tracker;
    }

    ~ScopedDependencyTracker() { trackerSlot() = previous_; }

    ScopedDependencyTracker(const ScopedDependencyTracker&) = delete;
    ScopedDependencyTracker& operator=(const ScopedDependencyTracker&) = delete;

private:
    DependencyTracker* previous_;
};

} // namespace jewel::detail
