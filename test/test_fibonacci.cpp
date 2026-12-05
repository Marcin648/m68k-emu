#include <catch2/catch_test_macros.hpp>
#include "m68k.hpp"
#include "test_helpers.hpp"

using namespace M68K;

TEST_CASE("Program: fibonacci", "[program]") {
    auto cpu = make_cpu();
    cpu.load_elf(M68K_TEST_BINARY_DIR "/fibonacci.elf");

    while (cpu.registers.get(REG_PC, SIZE_LONG) != 0x10058) {
        cpu.step();
    }

    uint32_t data_ptr = 0x4000;
    uint32_t data = cpu.bus.read(data_ptr, SIZE_LONG);

    CHECK(data == 6765);
}
