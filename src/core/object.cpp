#include <jewel/core/object.hpp>

#include <atomic>
#include <utility>

namespace jewel::detail {

struct RefCountBlock {
    std::atomic<std::uint32_t> strong{1};
};

bool tryAddStrongRef(const std::weak_ptr<RefCountBlock>& weak) noexcept {
    const std::shared_ptr<RefCountBlock> block = weak.lock();
    if (block == nullptr) {
        return false;
    }

    // The weak handle keeps the block alive, so this loop races with the last
    // release without touching freed memory.
    std::uint32_t count = block->strong.load(std::memory_order_acquire);
    while (count != 0) {
        if (block->strong.compare_exchange_weak(count, count + 1, std::memory_order_acq_rel,
                                                std::memory_order_acquire)) {
            return true;
        }
    }
    return false;
}

bool isExpired(const std::weak_ptr<RefCountBlock>& weak) noexcept {
    const std::shared_ptr<RefCountBlock> block = weak.lock();
    return block == nullptr || block->strong.load(std::memory_order_acquire) == 0;
}

} // namespace jewel::detail

namespace jewel {

Object::Object() noexcept : refBlock_(std::make_shared<detail::RefCountBlock>()) {}

Object::~Object() = default;

void Object::addRef() const noexcept {
    refBlock_->strong.fetch_add(1, std::memory_order_relaxed);
}

void Object::release() const noexcept {
    if (refBlock_->strong.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        delete const_cast<Object*>(this);
    }
}

std::uint32_t Object::refCount() const noexcept {
    return refBlock_->strong.load(std::memory_order_relaxed);
}

std::string_view Object::debugName() const noexcept {
    return debugName_;
}

void Object::setDebugName(std::string name) {
    debugName_ = std::move(name);
}

} // namespace jewel
