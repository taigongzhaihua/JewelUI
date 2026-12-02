#include <atomic>
#include <catch_amalgamated.hpp>
#include <chrono>
#include <memory>
#include <platform/api/platform.hpp>
#include <platform/win32/win32_internal.hpp>
#include <string>
#include <thread>
#include <vector>

namespace {

class RecordingSink : public jewel::platform::IInputSink {
public:
    void onPointerEvent(const jewel::platform::PointerEvent& event) override {
        lastPointer = event;
        ++pointerEvents;
        order.emplace_back("pointer");
    }

    void onKeyEvent(const jewel::platform::KeyEvent& event) override {
        lastKey = event;
        ++keyEvents;
        order.emplace_back("key");
    }

    void onTextEvent(const jewel::platform::TextEvent& event) override {
        lastText = event.text;
        ++textEvents;
        order.emplace_back("text");
    }

    void onFocusEvent(const jewel::platform::FocusEvent& event) override {
        focused = event.focused;
        ++focusEvents;
        order.emplace_back("focus");
    }

    void onDpiChanged(float scale) override {
        lastDpiScale = scale;
        ++dpiChanges;
        order.emplace_back("dpi");
    }

    void onResized(jewel::platform::Size size) override {
        lastSize = size;
        ++resizes;
        order.emplace_back("resize");
    }

    void onCloseRequested() override { ++closeRequests; }

    int pointerEvents = 0;
    int keyEvents = 0;
    int textEvents = 0;
    int focusEvents = 0;
    int dpiChanges = 0;
    int resizes = 0;
    int closeRequests = 0;
    float lastDpiScale = 0.0f;
    bool focused = false;
    jewel::platform::Size lastSize;
    jewel::platform::PointerEvent lastPointer;
    jewel::platform::KeyEvent lastKey;
    std::string lastText;
    std::vector<std::string> order;
};

struct PlatformFixture {
    PlatformFixture() : platform(jewel::platform::createPlatform()) {
        ready = static_cast<bool>(platform->initialize({}));
    }

    ~PlatformFixture() {
        if (platform) {
            platform->shutdown();
        }
    }

    PlatformFixture(const PlatformFixture&) = delete;
    PlatformFixture& operator=(const PlatformFixture&) = delete;

    std::unique_ptr<jewel::platform::IPlatform> platform;
    bool ready = false;
};

void drainThreadMessages() {
    MSG message{};
    while (::PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != FALSE) {
    }
}

HWND handleOf(const jewel::platform::IWindow& window) {
    return static_cast<HWND>(window.nativeHandle().value);
}

} // namespace

TEST_CASE("A window can be created, resized and closed", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    jewel::platform::WindowDesc desc;
    desc.title = "JewelUI 测试窗口";
    desc.size = {640.0f, 480.0f};
    desc.minSize = {200.0f, 150.0f};

    auto window = fixture.platform->createWindow(desc);
    if (!window) {
        WARN("window creation is unavailable in this session");
        return;
    }

    CHECK(window->nativeHandle());
    CHECK_FALSE(window->isClosed());
    CHECK(window->dpiScale() > 0.0f);
    CHECK(window->clientSize().width == Catch::Approx(640.0f).margin(4.0));

    window->show();
    window->hide();
    window->setTitle("renamed");
    window->setSize({800.0f, 600.0f});

    CHECK(window->clientSize().width == Catch::Approx(800.0f).margin(4.0));
    CHECK(window->clientSize().height == Catch::Approx(600.0f).margin(4.0));

    const jewel::platform::DisplayInfo display = window->display();
    CHECK(display.dpiScale > 0.0f);
    CHECK(display.workArea.width > 0.0f);
    CHECK(display.workArea.height > 0.0f);

    window->close();
    CHECK(window->isClosed());

    drainThreadMessages();
}

TEST_CASE("Closing the window ends the message loop", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    drainThreadMessages();

    jewel::platform::WindowDesc desc;
    desc.title = "JewelUI loop";
    auto window = fixture.platform->createWindow(desc);
    if (!window) {
        WARN("window creation is unavailable in this session");
        return;
    }

    window->show();

    const HWND handle = handleOf(*window);
    std::atomic<bool> loopExited{false};

    std::thread closer([handle] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        ::PostMessageW(handle, WM_CLOSE, 0, 0);
    });
    std::thread watchdog([platform = fixture.platform.get(), &loopExited] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!loopExited.load(std::memory_order_acquire) &&
               std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if (!loopExited.load(std::memory_order_acquire)) {
            platform->quit(1);
        }
    });

    fixture.platform->runMessageLoop();
    loopExited.store(true, std::memory_order_release);

    closer.join();
    watchdog.join();

    CHECK(window->isClosed());
    drainThreadMessages();
}

TEST_CASE("quit() ends the message loop", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    drainThreadMessages();

    std::atomic<bool> loopExited{false};
    std::thread quitter([platform = fixture.platform.get(), &loopExited] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        platform->quit(3);
        loopExited.store(true, std::memory_order_release);
    });

    fixture.platform->runMessageLoop();
    loopExited.store(true, std::memory_order_release);

    quitter.join();
    drainThreadMessages();
}

TEST_CASE("DPI changes resize the window and reach the sink", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    auto window = fixture.platform->createWindow({});
    if (!window) {
        WARN("window creation is unavailable in this session");
        return;
    }

    RecordingSink sink;
    window->setInputSink(&sink);

    RECT suggested{0, 0, 640, 480};
    ::SendMessageW(handleOf(*window),
                   WM_DPICHANGED,
                   MAKEWPARAM(144, 144),
                   reinterpret_cast<LPARAM>(&suggested));

    CHECK(sink.dpiChanges == 1);
    CHECK(sink.lastDpiScale == Catch::Approx(1.5f));
    CHECK(window->dpiScale() == Catch::Approx(1.5f));
    CHECK(window->size().width == Catch::Approx(640.0f / 1.5f).margin(1.0));

    window->setInputSink(nullptr);
    window->close();
    drainThreadMessages();
}

TEST_CASE("Input messages reach the sink in arrival order", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    auto window = fixture.platform->createWindow({});
    if (!window) {
        WARN("window creation is unavailable in this session");
        return;
    }

    RecordingSink sink;
    window->setInputSink(&sink);
    const HWND handle = handleOf(*window);

    ::SendMessageW(handle, WM_MOUSEMOVE, 0, MAKELPARAM(10, 20));
    ::SendMessageW(handle, WM_LBUTTONDOWN, 0, MAKELPARAM(10, 20));
    ::SendMessageW(handle, WM_LBUTTONUP, 0, MAKELPARAM(10, 20));
    ::SendMessageW(handle, WM_KEYDOWN, 'J', 0);
    ::SendMessageW(handle, WM_CHAR, 'J', 0);

    CHECK(sink.pointerEvents == 3);
    CHECK(sink.keyEvents == 1);
    CHECK(sink.textEvents == 1);
    CHECK(sink.lastText == "J");
    CHECK(sink.lastPointer.action == jewel::PointerAction::Up);
    CHECK(sink.order == std::vector<std::string>{"pointer", "pointer", "pointer", "key", "text"});

    window->setInputSink(nullptr);
    window->close();
    drainThreadMessages();
}

TEST_CASE("The swapchain owns the client area, not GDI", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    auto window = fixture.platform->createWindow({});
    if (!window) {
        WARN("window creation is unavailable in this session");
        return;
    }
    const HWND handle = handleOf(*window);

    // A class background brush would repaint the window on every resize and flash
    // over the presented frame.
    CHECK(::GetClassLongPtrW(handle, GCLP_HBRBACKGROUND) == 0);
    // Background erasing is swallowed instead of painted.
    CHECK(::SendMessageW(handle, WM_ERASEBKGND, 0, 0) == 1);
    // WM_PAINT only validates the update region.
    ::InvalidateRect(handle, nullptr, TRUE);
    ::SendMessageW(handle, WM_PAINT, 0, 0);
    CHECK(::GetUpdateRect(handle, nullptr, FALSE) == FALSE);

    window->setInputSink(nullptr);
    window->close();
    drainThreadMessages();
}
