// Compiled against `include/` only, so any third-party or platform dependency
// that leaks into a public header fails this translation unit.

#include <jewel/core/export.hpp>
#include <jewel/core/version.hpp>
#include <jewel/jewel.hpp>

#include <cstdio>

int main() {
    std::printf("public headers ok: JewelUI %s\n", JEWEL_VERSION_STRING);
    return 0;
}
