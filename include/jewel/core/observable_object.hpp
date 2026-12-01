#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include <jewel/core/object.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

/// Convenience base for view models: object lifetime plus a property-changed
/// feed that diagnostics and bindings can aggregate over.
///
/// Property members notify individually; call notifyPropertyChanged() to also
/// publish the aggregate event.
class JEWEL_API ObservableObject : public Object {
public:
    ObservableObject();
    ~ObservableObject() override;

    ObservableObject(const ObservableObject&) = delete;
    ObservableObject& operator=(const ObservableObject&) = delete;

    [[nodiscard]] Subscription subscribePropertyChanged(
        std::function<void(std::string_view propertyName)> handler);

protected:
    void notifyPropertyChanged(std::string_view propertyName);

private:
    struct Core;
    std::shared_ptr<Core> core_;
};

} // namespace jewel
