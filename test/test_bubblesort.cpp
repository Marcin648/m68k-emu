#include <catch2/catch_test_macros.hpp>
#include "m68k.hpp"
#include "test_helpers.hpp"

using namespace M68K;

TEST_CASE("Program: bubblesort", "[program]") {
    auto cpu = make_cpu();
    cpu.load_elf(M68K_TEST_BINARY_DIR "/bubblesort.elf");

    while (cpu.registers.get(REG_PC, SIZE_LONG) != 0x100c4) {
        cpu.step();
    }

    uint32_t data_ptr = 0x3000;
    uint32_t last_data = 0;
    for (size_t i = 0; i < 30; i++) {
        uint32_t data_addr = data_ptr + (i * SIZE_LONG);
        uint32_t data = cpu.bus.read(data_addr, SIZE_LONG);
        CHECK(last_data <= data);
        last_data = data;
    }
}
