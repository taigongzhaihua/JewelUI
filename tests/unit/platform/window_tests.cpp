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

    void onResized(jewel::Size size) override {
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
    jewel::Size lastSize;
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

TEST_CASE("TitleBarless keeps native window transitions without reserving a caption", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);
    jewel::platform::WindowDesc desc;
    desc.mode = jewel::platform::WindowMode::TitleBarless;
    desc.size = {600.0f, 360.0f};
    auto window = fixture.platform->createWindow(desc);
    REQUIRE(window);
    const HWND handle = handleOf(*window);
    const auto style = ::GetWindowLongPtrW(handle, GWL_STYLE);
    CHECK((style & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW);
    CHECK((style & WS_POPUP) == 0);
    CHECK(window->clientSize().height == Catch::Approx(360.0f).margin(1.0));

    window->show();
    window->setSize({640.0f, 400.0f});
    RECT outer{};
    REQUIRE(::GetWindowRect(handle, &outer));
    POINT origin{};
    REQUIRE(::ClientToScreen(handle, &origin));
    CHECK(origin.y == outer.top);
    CHECK(origin.x > outer.left);
    CHECK(::SendMessageW(handle, WM_NCHITTEST, 0, MAKELPARAM(origin.x + 80, origin.y + 1)) ==
          HTTOP);
    CHECK(::SendMessageW(handle, WM_NCHITTEST, 0, MAKELPARAM(origin.x + 80, origin.y + 32)) ==
          HTCLIENT);

    window->maximize();
    REQUIRE(window->isMaximized());
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    REQUIRE(::GetMonitorInfoW(::MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST), &monitor));
    origin = {};
    REQUIRE(::ClientToScreen(handle, &origin));
    CHECK(origin.y == Catch::Approx(monitor.rcWork.top).margin(1.0));
    window->restore();
    CHECK_FALSE(window->isMaximized());
    window->minimize();
    CHECK(window->isMinimized());
    window->restore();
    CHECK_FALSE(window->isMinimized());
    CHECK(window->clientSize().width == Catch::Approx(640.0f).margin(1.0));
    CHECK(window->clientSize().height == Catch::Approx(400.0f).margin(1.0));
    window->close();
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

TEST_CASE("A popup window is owned, stays out of the taskbar and lands where asked", "[window]") {
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    auto owner = fixture.platform->createWindow({});
    if (!owner) {
        WARN("window creation is unavailable in this session");
        return;
    }

    jewel::platform::WindowDesc desc;
    desc.title = "JewelUI 浮层";
    desc.mode = jewel::platform::WindowMode::Popup;
    desc.size = {240.0f, 120.0f};
    desc.minSize = {40.0f, 20.0f};
    desc.owner = owner->nativeHandle();
    desc.activatesOnShow = false;
    desc.position = jewel::Point{120.0f, 90.0f};

    auto popup = fixture.platform->createWindow(desc);
    REQUIRE(popup);
    const HWND popupHandle = handleOf(*popup);
    const LONG_PTR exStyle = ::GetWindowLongPtrW(popupHandle, GWL_EXSTYLE);

    // 归属关系交给系统（浮层因此永远在归属窗口之上、不进任务栏）；不激活则是两层：
    // 扩展样式管"点它也不抢焦点"，`show()` 管"出现的那一刻也不抢"。
    CHECK(::GetWindow(popupHandle, GW_OWNER) == handleOf(*owner));
    CHECK((exStyle & WS_EX_TOOLWINDOW) != 0);
    CHECK((exStyle & WS_EX_NOACTIVATE) != 0);

    // 要求的落点就是落点（同一显示器、装得下，因此不该被夹紧）。
    CHECK(popup->position().x == Catch::Approx(120.0f).margin(2.0));
    CHECK(popup->position().y == Catch::Approx(90.0f).margin(2.0));
    // 客户区铺满整个窗口矩形：那圈 `WS_THICKFRAME` 只是留给 DWM 画圆角与投影的，不能
    // 真的占用客户区，否则"要求的落点"会被边框宽度差几个像素、尺寸也会缩一圈。
    INFO("size " << popup->size().width << "x" << popup->size().height << " client "
                 << popup->clientSize().width << "x" << popup->clientSize().height);
    CHECK(popup->clientSize().width == Catch::Approx(popup->size().width).margin(1.0));
    CHECK(popup->clientSize().height == Catch::Approx(popup->size().height).margin(1.0));

    // 屏幕外的位置会被夹回工作区：浮层不会被要求显示在看不到的地方。
    popup->setPosition(jewel::Point{-4000.0f, -4000.0f});
    const jewel::platform::DisplayInfo display = popup->display();
    CHECK(popup->position().x >= display.workArea.x - 1.0f);
    CHECK(popup->position().y >= display.workArea.y - 1.0f);

    // 显示不激活：它是屏幕上多出来的一块，不该成为这个线程的输入目标。
    popup->show();
    CHECK(::GetActiveWindow() != popupHandle);
    popup->hide();

    popup->close();
    CHECK(popup->isClosed());
    CHECK_FALSE(owner->isClosed());
    owner->close();
    drainThreadMessages();
}

TEST_CASE("A transparent popup has no frame and is layered", "[window]") {
    // 逐像素透明的浮层必须自己决定剪影：窗口不能带 frame，否则 DWM 会在内容外面再画一圈
    // 边框与投影——那正是"透明窗口却有边框和阴影"的来源。样式位只在创建时给，因此这条
    // 只能靠真窗口验证。
    PlatformFixture fixture;
    REQUIRE(fixture.ready);

    auto owner = fixture.platform->createWindow({});
    if (!owner) {
        WARN("window creation is unavailable in this session");
        return;
    }

    jewel::platform::WindowDesc desc;
    desc.title = "JewelUI 透明浮层";
    desc.mode = jewel::platform::WindowMode::Popup;
    desc.size = {120.0f, 40.0f};
    desc.minSize = {1.0f, 1.0f};
    desc.owner = owner->nativeHandle();
    desc.activatesOnShow = false;
    desc.transparent = true;

    auto popup = fixture.platform->createWindow(desc);
    REQUIRE(popup);
    const HWND popupHandle = handleOf(*popup);
    const LONG_PTR style = ::GetWindowLongPtrW(popupHandle, GWL_STYLE);
    const LONG_PTR exStyle = ::GetWindowLongPtrW(popupHandle, GWL_EXSTYLE);

    CHECK((exStyle & WS_EX_LAYERED) != 0);
    CHECK((style & WS_THICKFRAME) == 0);
    CHECK((style & WS_CAPTION) == 0);

    // 分层窗口的客户区同样铺满窗口：尺寸给多少就是多少。
    CHECK(popup->clientSize().width == Catch::Approx(popup->size().width).margin(1.0));
    CHECK(popup->clientSize().height == Catch::Approx(popup->size().height).margin(1.0));

    popup->close();
    owner->close();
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

    // 窗口类若带背景画刷，每次调整大小都会重绘窗口，并盖住已呈现的帧造成闪烁。
    CHECK(::GetClassLongPtrW(handle, GCLP_HBRBACKGROUND) == 0);
    // 背景擦除被吞掉，而不是真的绘制。
    CHECK(::SendMessageW(handle, WM_ERASEBKGND, 0, 0) == 1);
    // `WM_PAINT` 只验证更新区域。
    ::InvalidateRect(handle, nullptr, TRUE);
    ::SendMessageW(handle, WM_PAINT, 0, 0);
    CHECK(::GetUpdateRect(handle, nullptr, FALSE) == FALSE);

    window->setInputSink(nullptr);
    window->close();
    drainThreadMessages();
}
