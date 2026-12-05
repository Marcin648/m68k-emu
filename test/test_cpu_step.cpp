#include <catch2/catch_test_macros.hpp>
#include "m68k.hpp"
#include "test_helpers.hpp"

using namespace M68K;

TEST_CASE("CPU step: moveq, moveq, addl", "[cpu]") {
    auto cpu = make_cpu();
    // 0:   7064            moveq #100,%d0
    // 2:   7264            moveq #100,%d1
    // 4:   d280            addl %d0,%d1

    uint32_t return_data;

    cpu.bus.write(0x1000, DataSize::SIZE_WORD, 0x7064); // moveq #100,%d0
    cpu.bus.write(0x1002, DataSize::SIZE_WORD, 0x7264); // moveq #100,%d1
    cpu.bus.write(0x1004, DataSize::SIZE_WORD, 0xD280); // addl %d0,%d1
    cpu.registers.set(REG_PC, SIZE_LONG, 0x1000);

    cpu.step();
    return_data = cpu.registers.get(REG_D0, DataSize::SIZE_LONG);
    CHECK(return_data == 100);

    cpu.step();
    return_data = cpu.registers.get(REG_D1, DataSize::SIZE_LONG);
    CHECK(return_data == 100);

    cpu.step();
    return_data = cpu.registers.get(REG_D1, DataSize::SIZE_LONG);
    CHECK(return_data == 200);
}
