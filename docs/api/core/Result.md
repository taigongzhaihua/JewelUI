# Result\<T\>、Error 与异常

[公开声明](../../../include/jewel/core/result.hpp) · [异步等待](Task.md) · [图像加载](../drawing.md)

先看函数的返回类型。`Result<T>` 把一次可恢复失败作为返回值交给调用方；有些接口（如 `Window::show()`）直接抛 `Error`。读取失败结果的 `value()` 不会原样抛出业务错误，而是报告调用方误用了结果。

## 构造与分支

```cpp
#include <jewel/core/result.hpp>
#include <cassert>

jewel::Result<int> checkedPage(int page, int total) {
    if (page < 1 || page > total)
        return jewel::Error{jewel::ErrorCode::InvalidArgument, "页码超出范围"};
    return page - 1;
}

void checkPage() {
    auto page = checkedPage(2, 3);
    assert(page && *page == 1);
    auto bad = checkedPage(4, 3);
    assert(!bad && bad.error().code == jewel::ErrorCode::InvalidArgument);
    assert(bad.valueOr(-1) == -1);
    jewel::Result<void> saved;
    saved.value();
}
```

`T` 不能是引用。`Result(T)` 构造成功，`Result(Error)` 构造失败。`Result<void>{}` 表示成功，没有对象可取。示例用 `-1` 作为不会与有效下标冲突的回退；需要展示具体失败原因时应保留错误分支。

| 接口 | 成功 | 失败 |
| --- | --- | --- |
| `hasValue()`、显式 `operator bool()` | `true` | `false` |
| `value()` | 左值返回引用，右值可移出；`void` 版本仅确认成功 | 抛 `LogicError` |
| `operator*`、`operator->` | 访问保存的值 | 抛 `LogicError` |
| `error()` | 抛 `LogicError` | 返回 `const Error&`，不要让引用活得比结果更久 |
| `valueOr(fallback)` | 复制或移动取值 | 将回退值转换为 `T`。函数实参会先求值，不是惰性回调 |

`Result<void>` 没有解引用、箭头和 `valueOr`。失败时同样使用 `error()`。不要把失败的 `Result<void>` 直接丢掉，否则调用方无法判断保存等操作是否完成。

## 如何分类处理

`Error` 派生自 `std::exception`，默认分类 `Internal`。`code` 用于程序判断，`message` 是开发者描述，`what()` 返回其字符指针。日志可用 `jewel::toString(error.code)`，不要从错误文字反推分类。

| `ErrorCode` | 常见处理 |
| --- | --- |
| `InvalidArgument`、`InvalidHandle` | 检查参数和对象生命周期，不原样重试已关闭的窗口 |
| `NotFound`、`IoError`、`ParseError` | 区分资源不存在、读取失败、内容无法解析，给出不同恢复入口 |
| `Unsupported` | 检查平台能力，使用明确支持的替代方案 |
| `OutOfMemory`、`DeviceLost`、`Internal` | 记录上下文并退出当前失败路径，不把失败解释为空内容 |
| `Cancelled` | 作为结果返回的取消；与异步等待抛出的 `OperationCancelled` 区分 |

`LogicError` 表示违反调用契约，应修正调用方式。`OperationCancelled` 是单独的异常类型，不是 `ErrorCode`；用 [Scheduler](Scheduler.md) 的 `run` 等待已取消工作时在 `co_await` 周围处理它。
