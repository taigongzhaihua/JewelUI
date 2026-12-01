#include "text/library.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H

#include <hb.h>
#include <hb-ft.h>

#include <mutex>
#include <string>

namespace jewel::detail {

namespace {

struct FreeTypeState {
    FT_Library library = nullptr;
    std::once_flag once;
};

FreeTypeState& state() {
    static FreeTypeState instance;
    return instance;
}

FT_Library sharedLibrary() {
    FreeTypeState& shared = state();
    std::call_once(shared.once, [&shared] {
        FT_Library library = nullptr;
        // The default system interface allocates through the CRT's malloc; a
        // failure here is fatal for text, and reported as a null handle.
        if (FT_Init_FreeType(&library) != 0) {
            library = nullptr;
        }
        shared.library = library;
    });
    return shared.library;
}

} // namespace

TextLibraryVersions textLibraryVersions() {
    TextLibraryVersions versions;
    if (FT_Library library = sharedLibrary(); library != nullptr) {
        FT_Int major = 0;
        FT_Int minor = 0;
        FT_Int patch = 0;
        FT_Library_Version(library, &major, &minor, &patch);
        versions.freetype = std::to_string(major) + "." + std::to_string(minor) + "." +
                            std::to_string(patch);
    }
    versions.harfbuzz = hb_version_string();
    return versions;
}

void* freeTypeLibraryHandle() {
    return sharedLibrary();
}

bool hasFreeTypeModule(std::string_view name) {
    FT_Library library = sharedLibrary();
    if (library == nullptr) {
        return false;
    }
    const std::string owned(name);
    return FT_Get_Module(library, owned.c_str()) != nullptr;
}

bool hasHarfBuzzShaper(std::string_view name) {
    const char* const* shapers = hb_shape_list_shapers();
    if (shapers == nullptr) {
        return false;
    }
    const std::string owned(name);
    for (const char* const* current = shapers; *current != nullptr; ++current) {
        if (owned == *current) {
            return true;
        }
    }
    return false;
}

bool hasHarfBuzzFreeTypeSupport() {
    // The bridge lives behind HAVE_FREETYPE in cmake/HarfBuzz.cmake. Taking its
    // address turns a missing bridge into a link error instead of a silent
    // downgrade to the built-in font funcs.
    using CreateFn = hb_font_t* (*)(FT_Face);
    CreateFn volatile create = &hb_ft_font_create_referenced;
    return create != nullptr;
}

} // namespace jewel::detail
