#pragma once

#include <memory>
#include <string>
#include <vector>

#include <jewel/core/result.hpp>
#include <platform/api/window.hpp>

namespace jewel::platform {

struct PlatformInit {
    /// Applies per-monitor V2 DPI awareness to the process.
    bool enableDpiAwareness = true;
    /// Initializes COM as an STA on the calling thread.
    bool initializeCom = true;
};

/// Platform back end: window factory plus the message pump.
class IPlatform {
public:
    IPlatform() = default;
    IPlatform(const IPlatform&) = delete;
    IPlatform& operator=(const IPlatform&) = delete;
    virtual ~IPlatform() = default;

    virtual jewel::Result<void> initialize(const PlatformInit& init) = 0;
    virtual void shutdown() = 0;

    /// Returns nullptr on failure; errors are logged.
    virtual std::unique_ptr<IWindow> createWindow(const WindowDesc& desc) = 0;

    /// Blocks until quit() is called or the last window closes.
    virtual void runMessageLoop() = 0;
    virtual void quit(int exitCode = 0) = 0;
};

/// Creates the platform back end for the configured JEWEL_PLATFORM.
std::unique_ptr<IPlatform> createPlatform();

/// Process command line as UTF-8, executable name first (argv layout). Filled
/// from GetCommandLineW on Windows, so non-ASCII arguments survive; empty when
/// the platform cannot provide it. Used when Application::run() gets no
/// arguments.
std::vector<std::string> commandLineArguments();

} // namespace jewel::platform
