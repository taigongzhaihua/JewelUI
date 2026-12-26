# 01 · 基础设施：对象模型、属性绑定与线程

本分册定义 JewelUI 的运行时地基：对象生命周期、属性系统、数据绑定、调度器、异步模型与线程规则。它被所有其他分册引用，任何实现都必须遵守这里的线程与所有权契约。

---

## 1. 对象模型

### 1.1 设计目标

- 使用者**不需要** `new`/`delete`，也不应看到裸指针所有权。
- 句柄可拷贝、可比较、可空；空句柄调用是明确错误而非 UB。
- 内部引用计数不暴露给 ABI；公开头文件不出现实现类型。
- 控件树、元素树、显示列表、场景快照的所有权关系单向、无环。

### 1.2 根类型 `Object`

```cpp
namespace jewel {

class JEWEL_API Object {
public:
    Object(const Object&) = delete;
    Object& operator=(const Object&) = delete;
    virtual ~Object();

    void addRef() const noexcept;
    void release() const noexcept;
    std::uint32_t refCount() const noexcept;   // 仅诊断用

    std::string_view debugName() const noexcept;
    void setDebugName(std::string name);

protected:
    Object() noexcept;
};

} // namespace jewel
```

约定：

- `Object` 只提供**侵入式引用计数**，不提供虚 `clone`、不提供 RTTI 依赖（内部可用 `typeid` 做元素匹配，但公开 API 不要求）。
- 构造即持有一个引用；`Ref<T>(T*)` 接管该引用，拷贝递增、移动转移。
- 引用计数为原子操作；`addRef`/`release` 为 `noexcept`。
- 计数值与弱引用控制块均为实现细节：公开头只出现前向声明与 `WeakRef` 使用的两个内部查询函数。
- Debug 名在对象发布给其他线程前设置；发布后只读访问是安全的。
- 最后一个引用释放时析构发生在**释放线程**；对线程归属对象（`DispatcherObject`）要求最后一个引用必须在归属线程释放（调试期断言）。

### 1.3 智能句柄 `Ref<T>` / `WeakRef<T>`

```cpp
template <class T>
class Ref {
public:
    using element_type = T;

    constexpr Ref() noexcept;
    constexpr Ref(std::nullptr_t) noexcept;
    explicit Ref(T* ptr) noexcept;                 // 接管一个已 retain 的指针（内部用）
    template <class U> requires std::convertible_to<U*, T*>
    Ref(const Ref<U>& other) noexcept;

    Ref(const Ref&) noexcept;
    Ref(Ref&&) noexcept;
    Ref& operator=(const Ref&) noexcept;
    Ref& operator=(Ref&&) noexcept;
    ~Ref();

    T* get() const noexcept;
    T* operator->() const noexcept;                // 空句柄 -> 断言/终止，不 UB
    T& operator*() const noexcept;
    explicit operator bool() const noexcept;
    void reset() noexcept;

    bool operator==(const Ref&) const noexcept = default;
};

template <class T> class WeakRef { /* 不延长生命周期，lock() 返回 Ref<T> 或空 */ };

} // namespace jewel
```

公开 API 中的句柄类型（`Element`、`Widget`、`Brush`、`Shape`、`Font`、`Bitmap` 等）都是**值语义的小对象**，内部持有 `Ref<Impl>` 或 `std::shared_ptr<const Impl>`。它们：

- 可跨线程拷贝（只读访问安全）；
- 不暴露 `Impl` 定义（PIMPL）；
- 不参与用户侧生命周期管理。

### 1.4 线程归属对象 `DispatcherObject`

```cpp
class JEWEL_API DispatcherObject : public Object {
public:
    Dispatcher& dispatcher() const noexcept;
    bool checkAccess() const noexcept;
    void verifyAccess() const;                     // 调试期断言，发布期空实现

protected:
    explicit DispatcherObject(Dispatcher& dispatcher);
};
```

- `Widget`、`Window`、`Application`、`ServiceHost` 的公开方法默认要求归属线程访问。
- 例外：标记为 `threadSafe` 的属性/查询方法（如 `Property::get`、`Element` 拷贝）可在任意线程调用。
- 调试构建下 `verifyAccess()` 失败会输出调用栈并终止；发布构建不做检查（零开销）。

### 1.5 所有权图

```text
Application
  └─ owns Window (Widget)
       └─ owns root Widget tree
            └─ owns child Widgets
                 └─ own State / animation channels

Element (immutable, refcounted) ──describe──► Widget
DisplayList (immutable) ◄──produce── Widget
SceneSnapshot (immutable) ◄──compose── DisplayList + layers
```

- 父控件拥有子控件；子控件只持有父的 `WeakRef`。
- `Element` 不拥有 `Widget`；`Widget` 由框架树持有。
- 绑定（Binding）对源对象使用 `WeakRef`，避免 ViewModel 被控件反向持有导致泄漏。

---

## 2. 属性系统

### 2.1 `Property<T>`

```cpp
template <class T>
class Property {
public:
    using value_type = T;

    Property();
    explicit Property(T initial);
    Property(const Property&) = delete;            // 属性不可拷贝，句柄可共享
    ~Property();

    T get() const;                                 // 任意线程，返回快照
    void set(T value);                             // 任意线程，值变化时同步通知
    void setAlways(T value);                       // 跳过相等短路，强制通知
    Property& operator=(T value) { set(std::move(value)); return *this; }

    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> fn);
    [[nodiscard]] Subscription subscribeChanged(std::function<void(const T& old, const T& now)> fn);

    bool equals(const T& value) const;
};

class Subscription { /* RAII；析构即退订；可 move，不可拷贝 */ };
```

配套基类（可选）：

```cpp
class ObservableObject : public Object {
public:
    // 便捷基类：为 ViewModel 提供调试名称与属性变更聚合
    std::string_view debugName() const noexcept;
    void setDebugName(std::string name);

protected:
    void notifyPropertyChanged(std::string_view propertyName);
};
```

行为契约：

- **线程安全**：`get`/`set` 可在任意线程调用；内部使用原子快照或读写锁（实现可替换）。
- **同步通知**：`subscribe` 的回调在调用 `set` 的线程同步触发；需要 UI 线程语义时由绑定层负责调度（见 2.4）。
- **相等短路**：`T` 支持 `operator==` 时，值未变化不通知；可用 `setAlways` 强制通知。
- **重入**：回调中再次 `set` 允许，但同一属性的重入深度上限为 16，超出视为循环依赖并报错。
- **异常**：回调抛出的异常被捕获并上报 `Application::onUnhandledException`，不向 `set` 调用者传播。
- **内存序**：至少 acquire/release；订阅表使用写时复制，回调期间允许退订。
- **便捷运算符**：对支持相应运算符的 `T`，`Property<T>` 转发 `++`、`--`、`+=`、`-=` 等（如 `++count`）。

### 2.2 `ObservableCollection<T>`

```cpp
enum class CollectionChangeKind { Add, Remove, Replace, Move, Reset };

struct CollectionChange {
    CollectionChangeKind kind;
    std::size_t index;
    std::size_t count;          // Add/Remove/Replace/Move 的数量
    std::size_t newIndex;       // Move 的目标位置
};

template <class T>
class ObservableCollection {
public:
    void add(T value);
    void insert(std::size_t index, T value);
    void removeAt(std::size_t index, std::size_t count = 1);
    void replace(std::size_t index, T value);
    void move(std::size_t from, std::size_t to);
    void clear();

    std::size_t size() const noexcept;
    std::vector<T> snapshot() const;               // 任意线程，返回一致性快照

    [[nodiscard]] Subscription subscribe(std::function<void(const CollectionChange&)> fn);
};
```

- 变更事件按发生顺序投递；`Reset` 之后不再补发细粒度事件。
- 绑定层把同一帧内的多次变更合并为一次列表差量（见 2.5）。
- 集合元素若为 `Object` 句柄，集合持有强引用；UI 列表通过 `WeakRef` 观察元素内部属性。

### 2.3 `Computed<T>`（依赖追踪）

```cpp
template <class T>
class Computed {
public:
    T get() const;                                 // 首次计算或依赖失效后重算
    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> fn);
};

template <class F>
auto computed(F&& fn);                             // 返回 Computed<std::invoke_result_t<F>>
```

实现要点：

- 求值时在线程局部设置"追踪上下文"；`Property::get`、`Computed::get`、`ObservableCollection::snapshot` 记录依赖。
- 任一依赖变更将 `Computed` 标记为 dirty，并通知其订阅者（惰性重算，合并同帧多次失效）。
- `subscribe` 时若尚未求值会先求值一次，保证依赖在建订阅时即已建立。
- 依赖失效沿 Computed 链向上传递，链上的下游值同样被标记为 dirty。
- 禁止在 `Computed` 内写属性或执行 I/O；调试期检测并报错。
- 依赖集合使用弱引用，避免生命周期泄漏。

### 2.4 绑定 `Binding<T>`

```cpp
enum class BindingMode { OneWay, TwoWay, OneTime, OneWayToSource };

template <class T>
class Binding {
public:
    using value_type = T;

    BindingMode mode() const noexcept;
    bool isConnected() const noexcept;             // 源对象是否仍存活
    bool canWrite() const noexcept;                // TwoWay/OneWayToSource 且源可写
    T value() const;                               // 当前快照（任意线程）

    void write(T value) const;                     // 写回通道；不可写时为空操作

    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> fn);

    template <class F>
    auto map(F&& fn) const;                        // 派生 Binding<U>

    Binding<T> withFallback(T fallback) const;
    Binding<T> withMode(BindingMode mode) const;
};

// 由属性/成员生成
template <class Owner, class T>
Binding<T> bind(Ref<Owner> owner, Property<T> Owner::* member);

template <class Owner, class T>
Binding<T> bind(WeakRef<Owner> owner, Property<T> Owner::* member);

template <class T>
Binding<T> bind(Property<T>& property);

template <class T>
Binding<T> bind(Computed<T>& computed);

template <class Owner, class T>
Binding<T> bind(Ref<Owner> owner, Computed<T> Owner::* member);

// 双向绑定：目标控件写回属性
template <class Owner, class T>
Binding<T> bindTwoWay(Ref<Owner> owner, Property<T> Owner::* member);

// 常量绑定（便于统一接口）
template <class T> Binding<T> constant(T value);
```

`ObservableObject` 是便捷基类（继承 `Object`），提供属性变更聚合与调试名称；不强制使用，ViewModel 也可以直接暴露 `Property<T>` 成员。

语义：

- `Binding` 是**只读生产者 + 可选写回通道**；控件属性接受 `Binding<T>` 时自动订阅。
- 订阅回调可能发生在任意线程；控件侧订阅必须经 `Dispatcher::post` 合并到 UI 线程（见 2.6）。
- 绑定源使用弱引用；源销毁后绑定进入 `Disconnected` 状态（`isConnected()` 变为 false，控件每帧检查，至多 1 帧内断开），订阅随控制块失效，不残留回调；控件保留最后值（可配置回退值）。
- 多次变更在同一帧内合并：每个（绑定，控件属性）对维护 dirty 标志，每帧最多应用一次。
- 双向绑定的写回路径：控件值变化 → 绑定写回 `Property::set` → 其他订阅者收到通知；写回可配置校验与防抖。

### 2.5 列表绑定

```cpp
template <class T, class ItemBuilder>
Element bindItems(ObservableCollection<T>& source, ItemBuilder&& build);
```

- 首次构建生成完整列表；后续按 `CollectionChange` 做插入/删除/替换/移动的差量。
- 与虚拟化的项布局（`ItemsLayout::Virtual`）协作：只对可见区间实例化控件。
- 列表差量在 UI 线程应用；集合变更事件先入队再合并。

### 2.6 绑定引擎（UI 线程）

```text
Property/Collection 变更（任意线程）
        │ 同步回调
        ▼
BindingEndpoint（每个控件属性一个）
        │ 若无 UI 访问权：post 到 Dispatcher（带 dirty 合并）
        ▼
UI 线程帧内 flush
        │ 读取最新快照，写入控件属性
        ▼
控件失效：局部重绘 / 标记布局 / 标记结构重建
```

规则：

- **不丢最后一次值**：dirty 合并只保留最新快照，但保证最终一致。
- **顺序**：同一属性按变更顺序；不同属性之间不保证跨源顺序。
- **异常隔离**：单个绑定失败不影响同帧其他绑定。
- **泄漏检测**：调试期统计未释放的 `BindingEndpoint` 与源对象，退出时报告。

### 2.7 异步数据与后端推送

```cpp
enum class AsyncState { Idle, Loading, Success, Error };

template <class T>
class AsyncValue {
public:
    AsyncState state() const;
    std::optional<T> value() const;
    std::string error() const;                     // 值语义，避免视图悬空

    [[nodiscard]] Subscription subscribe(std::function<void(const AsyncValue&)> fn);
    // subscribe 先以当前状态回调一次，便于控件立即渲染
    Task<void> reload();                           // 可 co_await；依赖 IDataSource（M6 前不提供）
};

class IDataSource {
public:
    virtual ~IDataSource();
    virtual Task<void> fetch(std::stop_token token = {}) = 0;
    [[nodiscard]] virtual Subscription subscribePush(
        std::function<void(std::span<const std::byte>)> onMessage) = 0;
};
```

- ViewModel 暴露 `AsyncValue<T>`；页面用状态机（分册 05）把 `Idle/Loading/Success/Error` 映射到不同控件。
- 后端推送在 IO lane 解码，结果通过 `Dispatcher::post` 合并到 UI 线程。
- `AsyncValue` 的变更与普通 `Property` 一样进入绑定引擎，不需要手写刷新逻辑。
- `IDataSource` 只是抽象；HTTP/WebSocket/gRPC 等实现放在应用侧或可选扩展库，框架不绑定协议。

---

## 3. 调度器与线程模型

### 3.1 线程拓扑

| 线程 | 数量 | 职责 | 归属对象 |
| --- | --- | --- | --- |
| UI 线程 | 1 | 消息泵、输入、绑定、Build、Layout、Paint | Widget 树、Window、输入状态 |
| 渲染线程 | 1 | 帧同步、上传、合批、提交、呈现 | Vulkan 设备、Swapchain、GPU 资源 |
| 录制工作线程 | 0..N | 并行录制次级命令缓冲 | 线程局部命令池 |
| 计算/IO 工作线程 | 0..M | 字体/图片/SVG 解析、数据服务、异步任务 | 无 UI 对象 |
| 平台线程 | 0..1 | 部分平台事件（如低层输入） | 平台句柄 |

默认：N = `min(4, hardware_concurrency - 2)`，M = `max(2, hardware_concurrency / 2)`；均可配置。

### 3.2 `Dispatcher`

```cpp
class Dispatcher {
public:
    static Dispatcher& current();                  // 当前线程的调度器；无则断言
    static Dispatcher* tryCurrent() noexcept;

    bool checkAccess() const noexcept;
    void verifyAccess() const;

    void post(std::function<void()> fn);           // 异步，任意线程
    void postDelayed(Duration delay, std::function<void()> fn);

    template <class F>
    auto invokeAsync(F&& fn) -> Task<std::invoke_result_t<F>>;

    void invoke(std::function<void()> fn);         // 同步；同线程直接执行，跨线程阻塞等待

    TimerId setTimer(Duration interval, std::function<void()> fn);
    void cancelTimer(TimerId id);

    FrameId requestFrame(std::function<void(FrameTime)> fn);
    void cancelFrame(FrameId id);
};
```

- `post` 为无锁 MPSC 队列（生产者任意线程，消费者唯一）；批量交换降低锁竞争。
- `runPending(maxCount)` 由消息循环每帧调用：在锁内批量换出队列，再在调用线程按 FIFO 执行；`pendingCount()` 用于诊断与背压观察。
- `setWakeHandler(handler)` 由宿主注册唤醒回调：队列由空变为非空或 `runPending()` 后仍有剩余工作时调用一次，同一批工作被抽取前不重复触发；`Application` 用它让 Win32 消息循环立即醒来。
- `invoke` 在 UI 线程调用自身时直接执行；渲染线程**禁止**同步 `invoke` UI 线程（防止优先级反转），只允许 `post`。
- 跨线程 `invoke` 超时（默认 5s）先按死锁报告（断言通道输出后终止），测试可替换该通道；随后抛出 `LogicError`。
- `invokeAsync` 在归属线程直接执行，否则投递任务并挂起，任务完成后在归属线程恢复协程。
- 每帧处理顺序：输入 → 定时器 → 绑定 flush → 动画（UI 通道）→ Build → Layout → Paint → 提交快照。
- 单帧任务预算可配置；超预算时剩余任务顺延到下一帧，但输入与绑定优先。

### 3.3 `Scheduler`

```cpp
enum class Lane { Compute, IO, Background };

class Scheduler {
public:
    static Scheduler& instance();
    Task<void> run(Lane lane, std::function<void()> fn, std::stop_token token = {});
    void post(Lane lane, std::function<void()> fn);
};
```

- **Compute**：短时 CPU 任务（几何布尔、SVG 编译、布局快照计算）。
- **IO**：阻塞任务（文件、字体扫描、图片解码、网络）。
- **Background**：低优先级维护（缓存清理、图集整理）。
- 每个 lane 拥有若干工作线程，各自维护双端队列：优先执行本队列尾部任务，空闲时从其他队列头部窃取。
- 任务支持 `std::stop_token` 取消；`currentStopToken()` 返回当前线程正在执行任务的 token，供嵌套代码查询。
- 所有 lane 的未捕获异常上报 `Application::onUnhandledException`。

### 3.4 协程 `Task<T>`

```cpp
template <class T = void>
class Task {
public:
    bool await_ready() const noexcept;
    void await_suspend(std::coroutine_handle<> h);
    T await_resume();
    // 可 co_await Dispatcher、Scheduler、AsyncValue、Task
};

Task<void> loadAsync();                            // 使用者可返回 Task
```

- 协程默认在调用线程启动，`co_await dispatcher.invokeAsync(...)` 切换到 UI 线程，`co_await Scheduler::run(Lane::IO, ...)` 切换到工作线程。
- 取消通过 `std::stop_token` 注入；协程在挂起点检查并抛出 `OperationCancelled`（或返回 `Result`，见 5.1）。
- 禁止在 UI 线程 `co_await` 一个永不完成的任务；调试期提供挂起超时告警。
- `Task` 句柄必须存活到其挂起点结束：句柄析构会销毁协程帧，因此不要把仍有其他线程可恢复的 `Task` 提前丢弃；即发即弃请用 `Scheduler::post`。

### 3.5 帧时钟

- `FrameClock` 由渲染线程驱动，基于 vsync 时间戳；向 UI 线程发布 `FrameTime{frameIndex, presentationTime, delta}`。
- UI 线程与渲染线程共享**同一个单调时间基准**（`FrameClock::now()`），因此同一动画在两个线程采样结果一致（见分册 05）。
- `tick()` 单调递增帧号；时间戳乱序时该帧 `delta` 置零，避免动画回退。
- 支持省电模式：无动画、无输入、无脏区时降低帧率（如 30Hz 或按需渲染）。

---

## 4. 线程安全规则

### 4.1 强制规则

1. Widget 树、可变布局状态、输入状态仅 UI 线程访问；异步布局只读不可变 `LayoutSnapshot`。
2. GPU 资源、Swapchain、命令池仅渲染线程访问。
3. `Property`、`ObservableCollection`、`Computed` 任意线程安全。
4. `Element`、`DisplayList`、`SceneSnapshot`、`LayoutSnapshot`、`LayoutResult` 不可变，可跨线程共享。
5. 平台窗口句柄仅 UI 线程访问；渲染线程通过 `ISurface` 的线程安全接口使用。
6. 任何跨线程回调都必须捕获 `WeakRef` 或值，不得捕获 Widget 裸指针。
7. 禁止在析构函数中向其他线程投递任务。
8. 布局 worker 不得调用 `Widget::measure`/`arrange` 或访问 `Widget`；自定义布局节点必须是只读快照上的纯计算。

### 4.2 同步原语

| 场景 | 机制 |
| --- | --- |
| UI 线程任务队列 | MPSC 无锁队列 + 批量交换 |
| 输入事件 | 平台消息泵直接投递到 UI 队列 |
| 帧快照交接 | 三缓冲 + 原子索引交换（无锁） |
| 渲染命令 | 每帧不可变场景，渲染线程独占 GPU 资源 |
| 属性通知 | 写时复制订阅表 + 原子快照 |
| 工作窃取 | 每线程双端队列 + 原子窃取 |

### 4.3 死锁与优先级反转

- UI 线程禁止同步等待渲染线程；渲染线程禁止同步等待 UI 线程。
- `Dispatcher::invoke` 跨线程带超时检测（默认 5s），超时输出双方调用栈并终止。
- 渲染线程可等待 GPU 栅栏，但必须有超时与设备丢失处理。
- 工作线程不得持有锁回调用户代码。

---

## 5. 错误处理与诊断

### 5.1 错误模型

```cpp
enum class ErrorCode {
    InvalidArgument, InvalidHandle, NotFound, IoError, ParseError,
    Unsupported, OutOfMemory, DeviceLost, Cancelled, Internal
};

struct Error {
    ErrorCode code;
    std::string message;
};

template <class T>
class Result {                                   // 类似 std::expected
public:
    bool hasValue() const noexcept;
    T& value();
    const Error& error() const noexcept;
};
```

- 编程错误（空句柄解引用、跨线程访问、非法参数）使用断言/异常 `jewel::LogicError`，不进入 `Result`。
- 可恢复错误（文件、解析、网络、设备丢失）使用 `Result<T>` 或 `Task<Result<T>>`。
- 渲染线程内部错误转换为 `DeviceLost` 事件，交由 Application 重建设备或退出。

### 5.2 日志与统计

```cpp
enum class LogLevel { Trace, Debug, Info, Warning, Error, Critical };
void log(LogLevel level, std::string_view message);
```

- 默认输出到调试器 + 可选文件/ETW。
- 帧统计：CPU 各阶段耗时、draw call、实例数、图集占用、上传字节、GPU 时间（若支持）。
- 对象统计：Widget 数、Element 数、绑定数、路径缓存条目、字体缓存条目。
- GPU 调试标记：`JEWEL_GPU_MARKER("AcrylicBlur")`，可在 RenderDoc 中看到。

### 5.3 调试可视化

- `JEWEL_DEBUG_LAYOUT=1`：绘制布局边界与约束。
- `JEWEL_DEBUG_DIRTY=1`：高亮脏区与重绘区域。
- `JEWEL_DEBUG_BATCHES=1`：按批次着色。
- `JEWEL_DEBUG_BINDINGS=1`：记录绑定建立/断开与更新次数。

---

## 6. 公开 API 示例

```cpp
#include <jewel/jewel.hpp>

using namespace jewel;

struct CounterViewModel : ObservableObject {
    Property<int> count{0};
    Property<std::string> name{"Jewel"};
    Computed<std::string> summary = computed([this] {
        return std::format("{}: {}", name.get(), count.get());
    });
};

void bindExample(TextBlock& label, TextBox& nameBox, Ref<CounterViewModel> vm) {
    label.text(bind(vm, &CounterViewModel::summary));

    nameBox.text(bindTwoWay(vm, &CounterViewModel::name));

    label.foreground(LinearGradientBrush{
        .start = {0.0f, 0.0f},
        .end   = {1.0f, 0.0f},
        .stops = {
            {0.0f, Color::fromHex(0x6C5CE7)},
            {1.0f, Color::fromHex(0x00CEC9)},
        },
    });

    // 后台线程更新，自动回到 UI 线程
    Scheduler::instance().post(Lane::IO, [vm] {
        vm->count.set(42);
    });
}
```

要点：

- `Property` 成员通过成员指针绑定，编译期检查类型，无字符串路径。
- `Computed` 自动追踪 `name` 与 `count` 的依赖。
- 绑定源弱引用；`vm` 销毁后控件保留最后值。
- 任何线程写属性都安全，UI 更新由绑定引擎合并。

---

## 7. 验收标准

- [ ] 空 `Ref` 解引用在调试期断言、发布期明确终止，不产生 UB。
- [ ] 10 万次 `Property::set` 跨线程压力测试无丢失最终值、无死锁。
- [ ] 同一帧 1 万次绑定更新合并后只产生一次布局/重绘。
- [ ] 绑定源销毁后 1 帧内进入 `Disconnected`，无回调、无泄漏。
- [ ] 线程归属检查在调试构建中可捕获全部跨线程误用用例。
- [ ] `Computed` 依赖追踪在动态分支下正确（条件变化触发依赖重算）。
