#include <catch2/catch_test_macros.hpp>

#include "m68k.hpp"
#include "bus.hpp"
#include "helpers.hpp"
#include "test_helpers.hpp"

using namespace M68K;

static void setup_cpu(CPU& cpu, uint16_t sr) {
    cpu.registers.set(REG_SR, SIZE_WORD, sr);
    cpu.registers.set(REG_A7, SIZE_LONG, 0x1000);
    cpu.registers.set(REG_PC, SIZE_LONG, 0x500);
    cpu.bus.write(0x500, SIZE_WORD, 0x4E72); // stop
    cpu.bus.write(0x502, SIZE_WORD, sr);
    cpu.bus.write(VECTOR_TRACE * 4, SIZE_LONG, 0x3000);
    cpu.bus.write((VECTOR_AUTOVECTOR + 1) * 4, SIZE_LONG, 0x3100);
}

TEST_CASE("STOP: stop #$2000", "[instruction][stop]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0x2000);

    cpu.step();
    CHECK(cpu.stopped == true);
    CHECK(cpu.registers.get(REG_SR, SIZE_WORD) == 0x2000);
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x504);

    cpu.step();
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x504);
}

TEST_CASE("STOP: resumed by interrupt", "[instruction][stop]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0x2000);

    cpu.step();
    cpu.interrupt(1);
    cpu.step();
    CHECK(cpu.stopped == false);
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x3100);
    CHECK(cpu.bus.read(0x0FFC, SIZE_LONG) == 0x504);
}

TEST_CASE("STOP: resumed by trace", "[instruction][stop]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0xA700);

    cpu.step();
    CHECK(cpu.stopped == false);
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x3000);
    CHECK(cpu.bus.read(0x0FFC, SIZE_LONG) == 0x504);
}

TEST_CASE("STOP: privilege violation", "[instruction][stop]") {
    check_privilege_violation(0x4E72);
}

TEST_CASE("STOP: disassembly", "[instruction][stop]") {
    auto state = make_state();
    state.bus.write(2, SIZE_WORD, 0x2700);
    CHECK(INSTRUCTION::Stop::create(0x4E72).get()->disassembly(state) == "stop #$2700");
}
