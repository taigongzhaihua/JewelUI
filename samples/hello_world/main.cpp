#include <jewel/jewel.hpp>
#include <platform/api/platform.hpp>

#include <iostream>
#include <memory>

int main() {
    std::cout << "JewelUI " << jewel::versionString() << '\n';

    // S0.5 drives the platform layer directly; Application takes this over in
    // S0.7 once the UI and window layers exist.
    auto platform = jewel::platform::createPlatform();
    if (const jewel::Result<void> initialized = platform->initialize({}); !initialized) {
        jewel::log(jewel::LogLevel::Error, initialized.error().message);
        return 1;
    }

    jewel::platform::WindowDesc desc;
    desc.title = "JewelUI";
    desc.size = {960.0f, 640.0f};

    const std::unique_ptr<jewel::platform::IWindow> window = platform->createWindow(desc);
    if (!window) {
        platform->shutdown();
        return 1;
    }

    window->show();
    platform->runMessageLoop();

    platform->shutdown();
    return 0;
}
