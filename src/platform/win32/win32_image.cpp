// WIC-backed image decoding. Everything WIC specific lives in this translation
// unit: the graphics layer only talks to platform/api/image_codec.hpp, so a
// Linux or macOS backend can supply its own decoder without touching Bitmap.

#include "win32_internal.hpp"

#include <platform/api/image_codec.hpp>

#include <wincodec.h>

#include <algorithm>
#include <string>
#include <vector>

#include <jewel/core/log.hpp>

namespace jewel::platform::win32 {

namespace {

/// Largest edge the decoder accepts; a hostile file must not be able to ask for
/// an unbounded allocation.
constexpr std::uint32_t kMaxImageDimension = 16384;

template <class T>
class ComPtr {
public:
    ComPtr() noexcept = default;
    ~ComPtr() { reset(); }

    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    ComPtr(ComPtr&& other) noexcept : pointer_(other.pointer_) { other.pointer_ = nullptr; }

    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset();
            pointer_ = other.pointer_;
            other.pointer_ = nullptr;
        }
        return *this;
    }

    T* get() const noexcept { return pointer_; }
    T* operator->() const noexcept { return pointer_; }
    T& operator*() const noexcept { return *pointer_; }
    T** address() noexcept { return &pointer_; }
    explicit operator bool() const noexcept { return pointer_ != nullptr; }

    void reset() noexcept {
        if (pointer_ != nullptr) {
            pointer_->Release();
            pointer_ = nullptr;
        }
    }

private:
    T* pointer_ = nullptr;
};

/// WIC needs COM on the calling thread. A thread that already uses another
/// apartment model (the UI thread is STA) is accepted instead of failing.
class ComScope {
public:
    ComScope() noexcept {
        result_ = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        owns_ = SUCCEEDED(result_);
    }
    ~ComScope() {
        if (owns_) {
            ::CoUninitialize();
        }
    }

    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

    bool usable() const noexcept { return owns_ || result_ == RPC_E_CHANGED_MODE; }
    HRESULT error() const noexcept { return result_; }

private:
    HRESULT result_ = E_FAIL;
    bool owns_ = false;
};

std::string hex(HRESULT result) {
    char buffer[16] = {};
    std::snprintf(buffer, sizeof(buffer), "0x%08lX", static_cast<unsigned long>(result));
    return buffer;
}

Result<ImageData> imageError(HRESULT result, std::string_view what) {
    ErrorCode code = ErrorCode::ParseError;
    if (result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ||
        result == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND) ||
        result == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) || result == E_ACCESSDENIED) {
        code = ErrorCode::IoError;
    } else if (result == WINCODEC_ERR_COMPONENTNOTFOUND ||
               result == WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT ||
               result == WINCODEC_ERR_UNKNOWNIMAGEFORMAT ||
               result == WINCODEC_ERR_BADHEADER) {
        code = ErrorCode::Unsupported;
    }
    const std::string message =
        std::string(what) + " failed with " + hex(result);
    log(LogLevel::Error, message);
    return Error{code, message};
}

ComPtr<IWICImagingFactory> createFactory() {
    ComPtr<IWICImagingFactory> factory;
    const HRESULT result = ::CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                              IID_PPV_ARGS(factory.address()));
    if (FAILED(result)) {
        return {};
    }
    return factory;
}

/// Normalises any decoded frame to straight RGBA8, which is what Bitmap and the
/// uploader expect.
Result<ImageData> readFrame(IWICImagingFactory& factory, IWICBitmapDecoder& decoder) {
    ComPtr<IWICBitmapFrameDecode> frame;
    if (const HRESULT result = decoder.GetFrame(0, frame.address()); FAILED(result)) {
        return imageError(result, "IWICBitmapDecoder::GetFrame");
    }

    ComPtr<IWICFormatConverter> converter;
    if (const HRESULT result = factory.CreateFormatConverter(converter.address()); FAILED(result)) {
        return imageError(result, "IWICImagingFactory::CreateFormatConverter");
    }
    if (const HRESULT result = converter->Initialize(
            frame.get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0,
            WICBitmapPaletteTypeCustom);
        FAILED(result)) {
        return imageError(result, "IWICFormatConverter::Initialize");
    }

    UINT width = 0;
    UINT height = 0;
    if (const HRESULT result = converter->GetSize(&width, &height); FAILED(result)) {
        return imageError(result, "IWICBitmapSource::GetSize");
    }
    if (width == 0 || height == 0 || width > kMaxImageDimension || height > kMaxImageDimension) {
        return Error{ErrorCode::Unsupported,
                     "image size " + std::to_string(width) + "x" + std::to_string(height) +
                         " is not supported"};
    }

    const UINT stride = width * 4;
    ImageData image;
    image.width = width;
    image.height = height;
    image.rgba.resize(static_cast<std::size_t>(stride) * height);
    if (const HRESULT result =
            converter->CopyPixels(nullptr, stride, static_cast<UINT>(image.rgba.size()),
                                  image.rgba.data());
        FAILED(result)) {
        return imageError(result, "IWICBitmapSource::CopyPixels");
    }
    return image;
}

} // namespace

Result<ImageData> decodeImageFromFile(std::string_view utf8Path) {
    const ComScope com;
    if (!com.usable()) {
        return imageError(com.error(), "CoInitializeEx");
    }
    ComPtr<IWICImagingFactory> factory = createFactory();
    if (!factory) {
        return Error{ErrorCode::Unsupported, "the Windows Imaging Component is unavailable"};
    }

    const std::wstring path = toUtf16(utf8Path);
    ComPtr<IWICBitmapDecoder> decoder;
    if (const HRESULT result = factory->CreateDecoderFromFilename(
            path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
            decoder.address());
        FAILED(result)) {
        return imageError(result, "IWICImagingFactory::CreateDecoderFromFilename");
    }
    return readFrame(*factory, *decoder);
}

Result<ImageData> decodeImageFromMemory(std::span<const std::byte> encoded) {
    if (encoded.empty()) {
        return Error{ErrorCode::InvalidArgument, "the encoded image is empty"};
    }
    const ComScope com;
    if (!com.usable()) {
        return imageError(com.error(), "CoInitializeEx");
    }
    ComPtr<IWICImagingFactory> factory = createFactory();
    if (!factory) {
        return Error{ErrorCode::Unsupported, "the Windows Imaging Component is unavailable"};
    }

    ComPtr<IWICStream> stream;
    if (const HRESULT result = factory->CreateStream(stream.address()); FAILED(result)) {
        return imageError(result, "IWICImagingFactory::CreateStream");
    }
    if (const HRESULT result = stream->InitializeFromMemory(
            reinterpret_cast<BYTE*>(const_cast<std::byte*>(encoded.data())),
            static_cast<DWORD>(encoded.size()));
        FAILED(result)) {
        return imageError(result, "IWICStream::InitializeFromMemory");
    }

    ComPtr<IWICBitmapDecoder> decoder;
    if (const HRESULT result =
            factory->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnDemand,
                                             decoder.address());
        FAILED(result)) {
        return imageError(result, "IWICImagingFactory::CreateDecoderFromStream");
    }
    return readFrame(*factory, *decoder);
}

} // namespace jewel::platform::win32

namespace jewel::platform {

Result<ImageData> decodeImageFromFile(std::string_view utf8Path) {
    return win32::decodeImageFromFile(utf8Path);
}

Result<ImageData> decodeImageFromMemory(std::span<const std::byte> encoded) {
    return win32::decodeImageFromMemory(encoded);
}

} // namespace jewel::platform
