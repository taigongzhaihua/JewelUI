// 单独运行 [gallery]：每进程一次真实窗口首帧，后续在同一控件树上分段计时。
#include "gallery_window.hpp"
#include "heap_sample.hpp"
#include "render/api/scene_builder.hpp"
#include "render/path_sdf.hpp"
#include "text/glyph_cache.hpp"
#include "ui/layout_data.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

#include <jewel/ui/controls/scroll_content_presenter.hpp>

#include <catch_amalgamated.hpp>
#include <algorithm>
#include <chrono>
#include <string_view>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>

namespace {

using Clock = std::chrono::steady_clock;

double elapsed(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::size_t privateBytes() {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    REQUIRE(GetProcessMemoryInfo(GetCurrentProcess(),
                                 reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                                 sizeof(counters)));
    return counters.PrivateUsage;
}

std::size_t nodeCount(const jewel::Widget& root) {
    std::size_t count = 1;
    for (const auto& child : root.children()) {
        count += nodeCount(*child);
    }
    return count;
}

template <typename T>
T* findControl(jewel::Widget& root) {
    if (auto* control = dynamic_cast<T*>(&root)) {
        return control;
    }
    for (const auto& child : root.children()) {
        if (auto* control = findControl<T>(*child)) {
            return control;
        }
    }
    return nullptr;
}

struct Sample {
    double update;
    double compose;
    double flatten;
    double total;
    double damage;
    double blocks;
};

void report(const char* name, std::vector<Sample>& samples) {
    REQUIRE_FALSE(samples.empty());
    const auto median = [&](auto field) {
        std::ranges::sort(samples, {}, field);
        const auto mid = samples.size() / 2;
        return (samples[mid].*field + samples[(samples.size() - 1) / 2].*field) / 2;
    };
    const auto total = median(&Sample::total);
    const auto p95 = samples[(samples.size() * 95 - 1) / 100].total;
    WARN("Gallery " << name << " n=" << samples.size() << " update=" << median(&Sample::update)
         << " compose=" << median(&Sample::compose) << " flatten=" << median(&Sample::flatten)
         << " total=" << total << " p95=" << p95 << " damage=" << median(&Sample::damage)
         << " blocks=" << median(&Sample::blocks));
    samples.clear();
}

void profileVectorScene(const jewel::render::SceneSnapshot& scene) {
    std::vector<double> cold, warm;
    std::size_t paths = 0;
    for (int i = 0; i < 5; ++i) {
        jewel::render::clearPathSdfCache();
        const auto start = Clock::now();
        const auto first = jewel::render::buildScene(scene);
        cold.push_back(elapsed(start));
        paths = jewel::render::pathSdfCacheSize();
        REQUIRE(paths > 0);
        const auto repeat = Clock::now();
        const auto next = jewel::render::buildScene(scene);
        warm.push_back(elapsed(repeat));
        CHECK(jewel::render::pathSdfCacheSize() == paths);
        CHECK(first.instances.size() == next.instances.size());
        CHECK(first.images.size() == next.images.size());
    }
    std::ranges::sort(cold);
    std::ranges::sort(warm);
    WARN("Gallery vector paths=" << paths << " items=" << scene.items.size()
         << " cold=" << cold[2] << " warm=" << warm[2]);
}

struct GalleryProbe final : jewel::Application {
    static inline Clock::time_point start;
    static inline bool completed = false;

    void onStart() override {
        const auto started = Clock::now();
        jewel::Ref<gallery::GalleryWindow> window(new gallery::GalleryWindow());
        const auto constructed = Clock::now();
        window->prepare();
        const double prepared = elapsed(start);
        const auto readyBytes = privateBytes();
        auto* frame = findControl<jewel::Frame>(*window);
        REQUIRE(frame);
        REQUIRE(frame->currentPageView());
        REQUIRE(frame->currentPageView()->key() == "Home");
        jewel::detail::SceneBuildOptions view;
        view.viewport = window->getProperty(jewel::Window::ClientSizeProperty);
        view.dpiScale = window->dpiScale();
        view.incrementalDamage = true;
        REQUIRE(view.viewport.width > 0);
        REQUIRE(view.viewport.height > 0);
        const auto initMs = std::chrono::duration<double, std::milli>(started - start).count();
        const auto constructMs = std::chrono::duration<double, std::milli>(constructed - started).count();
        WARN("Gallery preparedMs=" << prepared << " init=" << initMs << " construct=" << constructMs
             << " prepare=" << prepared - initMs - constructMs << " privateBytes=" << readyBytes
             << " nodes=" << nodeCount(*window)
             << " viewport=" << view.viewport.width << "x" << view.viewport.height << " dpi=" << view.dpiScale);

        jewel::detail::Reconciler reconciler;
        jewel::detail::GlyphCache glyphs;
        jewel::detail::SceneComposer composer(glyphs);
        jewel::render::SceneFlattenCache cache;
        jewel::render::BuiltScene output;
        std::vector<Sample> samples;
        // 使用独立的 CPU 缓存，不改窗口交换链，也不把同步首帧的时间计入交互。
        const auto measure = [&](auto action) {
            const auto begin = Clock::now();
            action();
            const auto& content = window->contentView();
            const bool rebuilt = content && reconciler.mountHosted(*content).changed();
            const bool pumped = reconciler.pumpRebuilds(*window).changed();
            if (rebuilt || pumped || jewel::detail::WidgetAccess::layoutRequested(*window)) {
                jewel::detail::LayoutAccess::layoutInPlace(*window, view.viewport, view.dpiScale);
            }
            const auto layout = Clock::now();
            const auto scene = composer.build(*window, view);
            const auto composed = Clock::now();
            cache.build(scene, output);
            const auto total = elapsed(begin);
            REQUIRE_FALSE(output.instances.empty());
            const auto visible = scene.damage.bounds.intersected({0, 0, view.viewport.width, view.viewport.height});
            const double area = visible.width * visible.height / (view.viewport.width * view.viewport.height);
            const auto update = std::chrono::duration<double, std::milli>(layout - begin).count();
            const auto compose = std::chrono::duration<double, std::milli>(composed - layout).count();
            samples.push_back({update, compose, total - update - compose, total,
                               scene.damage.entireTarget ? 1.0 : area,
                               static_cast<double>(scene.items.frozenBlockCount())});
        };
        measure([] {});
        samples.clear();
        auto* scroller = findControl<jewel::ScrollContentPresenter>(*frame->currentPageView());
        REQUIRE(scroller);
        scroller->animateOffsetTo({0, 600});
        REQUIRE(scroller->isOffsetAnimating());
        const auto target = scroller->scrollTarget();
        auto* scheduler = window->animationScheduler();
        REQUIRE(scheduler);
        for (int i = 0; i < 120 && scroller->isOffsetAnimating(); ++i) {
            measure([&] { scheduler->advance(std::chrono::milliseconds(16)); });
        }
        CHECK_FALSE(scroller->isOffsetAnimating());
        REQUIRE(scroller->scrollOffset().y > 0);
        CHECK(scroller->scrollOffset() == target);
        report("scroll", samples);

        REQUIRE(frame->navigateTo<gallery::ButtonPage>());
        measure([] {});
        samples.clear();
        auto* option = findControl<jewel::ToggleSwitch>(*frame->currentPageView());
        REQUIRE(option);
        for (int i = 0; i < 20; ++i) {
            const bool checked = option->isChecked();
            measure([&] { option->toggle(); });
            CHECK(option->isChecked() != checked);
        }
        report("toggle", samples);
        const auto before = privateBytes();
        const auto initialNodes = nodeCount(*window);
        std::string_view slowest;
        std::string_view previous = "Button";
        std::string_view from;
        Sample worst{};
        Sample vectorPage{};
        for (const auto& entry : gallery::catalog) {
            CAPTURE(entry.name);
            bool opened = false;
            measure([&] { opened = entry.navigate(*frame); });
            REQUIRE(opened);
            REQUIRE(frame->currentPageView());
            REQUIRE(frame->currentPageView()->key() == entry.name);
            if (entry.name == gallery::VectorImagePage::info.name) {
                vectorPage = samples.back();
            }
            if (samples.back().total > worst.total) {
                from = previous;
                slowest = entry.name;
                worst = samples.back();
            }
            previous = entry.name;
        }
        report("navigate", samples);
        WARN("Gallery vectorPage ms=" << vectorPage.total << " update=" << vectorPage.update
             << " compose=" << vectorPage.compose << " flatten=" << vectorPage.flatten);
        WARN("Gallery slowest=" << slowest << " from=" << from << " ms=" << worst.total
             << " update=" << worst.update << " compose=" << worst.compose << " flatten=" << worst.flatten);
        const auto depth = frame->backDepth();
        REQUIRE(depth >= std::size(gallery::catalog));
        for (std::size_t i = std::size(gallery::catalog) - 1; i > 0; --i) {
            bool returned = false;
            measure([&] { returned = frame->goBack(); });
            REQUIRE(returned);
            REQUIRE(frame->currentPageView());
            CHECK(frame->currentPageView()->key() == gallery::catalog[i - 1].name);
        }
        report("back", samples);
        const auto after = privateBytes();
        const auto historyNodes = nodeCount(*window);
        frame->clearHistory();
        CHECK_FALSE(frame->canGoBack());
        CHECK_FALSE(frame->canGoForward());
        const auto cleared = privateBytes();
        WARN("Gallery history=" << depth << " before=" << before << " after=" << after
             << " cleared=" << cleared << " initialNodes=" << initialNodes
             << " historyNodes=" << historyNodes << " clearedNodes=" << nodeCount(*window));
        // 单独从当前页进入矢量页；清空共享距离场缓存的实验放在所有常规采样之后。
        REQUIRE(frame->navigateTo<gallery::VectorImagePage>());
        measure([] {});
        profileVectorScene(composer.build(*window, view));

        // 固定同一活动页，分开测量历史释放与下一帧缓存更新。
        REQUIRE(frame->navigateTo<gallery::ButtonPage>());
        frame->clearHistory();
        measure([] {});
        auto* anchor = frame->currentPageView();
        REQUIRE(anchor);
        auto* toggle = findControl<jewel::ToggleSwitch>(*anchor);
        REQUIRE(toggle);
        const bool original = toggle->isChecked();
        measure([&] { toggle->toggle(); });
        REQUIRE(toggle->isChecked() != original);
        const auto baselineNodes = nodeCount(*window);
        std::vector<jewel::WeakRef<jewel::Widget>> pages;
        pages.reserve(std::size(gallery::catalog));
        samples.reserve(2 * std::size(gallery::catalog));
        cache.clear();
        jewel::render::clearPathSdfCache();
        for (int round = 1; round <= 8; ++round) {
            samples.clear();
#if defined(_MSC_VER)
            const auto baseline = heap().second;
#endif
            for (const auto& entry : gallery::catalog) {
                bool opened = false;
                measure([&] { opened = entry.navigate(*frame); });
                REQUIRE(opened);
                auto* page = frame->currentPageView();
                REQUIRE(page);
                REQUIRE(page->parent());
                const auto& children = page->parent()->children();
                REQUIRE(children.size() == 1);
                REQUIRE(children.front().get() == page);
                pages.emplace_back(children.front());
            }
            REQUIRE(frame->backDepth() == pages.size());
            for (std::size_t i = pages.size(); i > 0; --i) {
                REQUIRE(pages[i - 1].lock().get() == frame->currentPageView());
                bool returned = false;
                measure([&] { returned = frame->goBack(); });
                REQUIRE(returned);
            }
            REQUIRE(frame->currentPageView() == anchor);
            REQUIRE(findControl<jewel::ToggleSwitch>(*anchor) == toggle);
            REQUIRE(toggle->isChecked() != original);
            REQUIRE(frame->forwardDepth() == pages.size());
            REQUIRE(std::ranges::none_of(pages, [](const auto& page) { return page.expired(); }));
            const auto fullNodes = nodeCount(*window);
            const auto fullPrivate = privateBytes();
#if defined(_MSC_VER)
            const auto full = heap().second;
#endif
            const auto clearStart = Clock::now();
            frame->clearHistory();
            const auto clearMs = elapsed(clearStart);
            REQUIRE(std::ranges::all_of(pages, [](const auto& page) { return page.expired(); }));
            pages.clear();
            REQUIRE(nodeCount(*window) == baselineNodes);
#if defined(_MSC_VER)
            const auto released = heap().second;
#endif
            samples.clear();
            measure([] {});
            REQUIRE(frame->currentPageView() == anchor);
            REQUIRE(findControl<jewel::ToggleSwitch>(*anchor) == toggle);
            REQUIRE(toggle->isChecked() != original);
            const auto settledPrivate = privateBytes();
            const auto blocks = cache.cachedBlocks();
            const auto paths = jewel::render::pathSdfCacheSize();
#if defined(_MSC_VER)
            const auto settled = heap().second;
#endif
            cache.clear();
#if defined(_MSC_VER)
            const auto trimmed = heap().second;
#endif
            jewel::render::clearPathSdfCache();
#if defined(_MSC_VER)
            const auto noPaths = heap().second;
            WARN("Gallery heap round=" << round << " baseline=" << baseline << " full=" << full
                 << " released=" << released << " settled=" << settled << " trimmed=" << trimmed
                 << " noPaths=" << noPaths);
#endif
            WARN("Gallery retention round=" << round << " nodes=" << baselineNodes
                 << " fullNodes=" << fullNodes << " fullPrivate=" << fullPrivate
                 << " settledPrivate=" << settledPrivate << " clearMs=" << clearMs
                 << " blocks=" << blocks << " paths=" << paths
                 << " atlas=" << glyphs.pageCount() << " glyphs=" << glyphs.entryCount());
        }
        window->close();
        completed = true;
        requestExit(0);
    }
};

} // namespace

TEST_CASE("Profiling Gallery startup and interaction", "[.][perf][gallery]") {
    char name[] = "gallery_bench";
    char* args[]{name};
    GalleryProbe::completed = false;
    GalleryProbe::start = Clock::now();
    const int code = jewel::Application::run<GalleryProbe>(1, args);
    REQUIRE(code == 0);
    REQUIRE(GalleryProbe::completed);
}
