#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <jewel/core/export.hpp>

namespace jewel {

template <class T>
class WeakRef;

namespace detail {

/// Opaque reference state; defined in src/core/object.cpp so the counting
/// implementation stays out of the public headers.
struct RefCountBlock;

/// Acquires a strong reference through a weak handle. Returns false when the
/// object is already gone. Used by WeakRef::lock.
JEWEL_API bool tryAddStrongRef(const std::weak_ptr<RefCountBlock>& block) noexcept;

/// True when the handle no longer refers to a live object.
JEWEL_API bool isExpired(const std::weak_ptr<RefCountBlock>& block) noexcept;

} // namespace detail

/// Root of every JewelUI object.
///
/// Objects are reference counted intrusively: construction yields exactly one
/// reference, which a Ref<T> adopts. The object is destroyed when the last
/// reference is released, on whichever thread performs that release.
class JEWEL_API Object {
public:
    Object(const Object&) = delete;
    Object& operator=(const Object&) = delete;
    virtual ~Object();

    void addRef() const noexcept;
    void release() const noexcept;

    /// Diagnostics only; never make ownership decisions from it.
    std::uint32_t refCount() const noexcept;

    /// Name used by logs and diagnostics. Set it before the object is shared
    /// with other threads; concurrent reads are safe afterwards.
    std::string_view debugName() const noexcept;
    void setDebugName(std::string name);

protected:
    Object() noexcept;

private:
    template <class T>
    friend class WeakRef;

    std::shared_ptr<detail::RefCountBlock> refBlock_;
    std::string debugName_;
};

} // namespace jewel
