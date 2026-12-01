#include <jewel/graphics/bitmap.hpp>

#include <utility>
#include <vector>

namespace jewel {

struct Bitmap::Data {
    Size pixelSize;
    bool premultiplied = false;
    std::vector<std::uint8_t> rgba;
};

Bitmap Bitmap::fromPixels(Size pixelSize, std::span<const std::uint8_t> rgba,
                           bool premultiplied) {
    if (pixelSize.width <= 0.0f || pixelSize.height <= 0.0f) {
        return Bitmap{};
    }
    const auto width = static_cast<std::size_t>(pixelSize.width);
    const auto height = static_cast<std::size_t>(pixelSize.height);
    if (rgba.size() != width * height * 4) {
        return Bitmap{};
    }

    auto data = std::make_shared<Data>();
    data->pixelSize = Size{static_cast<float>(width), static_cast<float>(height)};
    data->premultiplied = premultiplied;
    data->rgba.assign(rgba.begin(), rgba.end());

    Bitmap bitmap;
    bitmap.data_ = std::move(data);
    return bitmap;
}

Result<Bitmap> Bitmap::loadFromFile(std::string_view path) {
    return Error{ErrorCode::Unsupported,
                 "bitmap decoding arrives with the WIC integration; '" + std::string(path) +
                     "' was not loaded"};
}

Result<Bitmap> Bitmap::decode(std::span<const std::byte>) {
    return Error{ErrorCode::Unsupported,
                 "bitmap decoding arrives with the WIC integration"};
}

Size Bitmap::pixelSize() const noexcept {
    return data_ != nullptr ? data_->pixelSize : Size{};
}

bool Bitmap::isPremultiplied() const noexcept {
    return data_ != nullptr && data_->premultiplied;
}

std::span<const std::uint8_t> Bitmap::pixels() const noexcept {
    return data_ != nullptr ? std::span<const std::uint8_t>{data_->rgba} : std::span<const std::uint8_t>{};
}

std::size_t Bitmap::hash() const noexcept {
    return std::hash<const void*>{}(data_.get());
}

} // namespace jewel
