#include <catch2/catch_test_macros.hpp>

#include "m68k.hpp"
#include "bus.hpp"
#include "helpers.hpp"
#include "test_helpers.hpp"

using namespace M68K;

static void setup_cpu(CPU& cpu, uint16_t opcode) {
    cpu.registers.set(REG_A7, SIZE_LONG, 0x1000);
    cpu.registers.set(REG_PC, SIZE_LONG, 0x400);
    cpu.bus.write(0x400, SIZE_WORD, opcode);
    cpu.bus.write(VECTOR_ADDRESS_ERROR * 4, SIZE_LONG, 0x4000);
}

TEST_CASE("Address error: CPU read/write odd address", "[exception][address_error]") {
    auto state = make_state();
    state.bus.write(0x00, SIZE_LONG, 0xAABBCCDD);

    CHECK(state.read(0x01, SIZE_BYTE) == 0xBB);
    state.write(0x01, SIZE_BYTE, 0x11);
    CHECK(state.address_error.pending == false);

    CHECK(state.read(0x01, SIZE_WORD) == 0);
    CHECK(state.address_error.pending == true);
    CHECK(state.address_error.read == true);
    CHECK(state.address_error.address == 0x01);

    state.address_error = AddressError();
    state.write(0x03, SIZE_LONG, 0x12345678);
    CHECK(state.address_error.pending == true);
    CHECK(state.address_error.read == false);
    CHECK(state.address_error.address == 0x03);
    CHECK(state.bus.read(0x00, SIZE_LONG) == 0xAA11CCDD);
}

TEST_CASE("Address error: odd read", "[exception][address_error]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0x3010); // move.w (A0), D0
    cpu.registers.set(REG_A0, SIZE_LONG, 0x2001);

    cpu.step();
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x4000);
    CHECK(cpu.registers.get(REG_SR, SIZE_WORD) == 0x2704);
    CHECK(cpu.registers.get(REG_A7, SIZE_LONG) == 0x0FF2);
    CHECK(cpu.bus.read(0x0FF2, SIZE_WORD) == 0x001D);
    CHECK(cpu.bus.read(0x0FF4, SIZE_LONG) == 0x2001);
    CHECK(cpu.bus.read(0x0FF8, SIZE_WORD) == 0x3010);
    CHECK(cpu.bus.read(0x0FFA, SIZE_WORD) == 0x2704);
    CHECK(cpu.bus.read(0x0FFC, SIZE_LONG) == 0x402);
}

TEST_CASE("Address error: odd write from user mode", "[exception][address_error]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0x3080); // move.w D0, (A0)
    cpu.registers.set_usp(0x2000);
    cpu.registers.set(REG_SR, SIZE_WORD, 0x0000);
    cpu.registers.set(REG_A0, SIZE_LONG, 0x2001);
    cpu.registers.set(REG_D0, SIZE_LONG, 0x1234);

    cpu.step();
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x4000);
    CHECK(cpu.registers.get(REG_SR, SIZE_WORD) == 0x2000);
    CHECK(cpu.registers.get_usp() == 0x2000);
    CHECK(cpu.registers.get_ssp() == 0x0FF2);
    CHECK(cpu.bus.read(0x0FF2, SIZE_WORD) == 0x0009);
    CHECK(cpu.bus.read(0x0FF4, SIZE_LONG) == 0x2001);
    CHECK(cpu.bus.read(0x0FFA, SIZE_WORD) == 0x0000);
}

TEST_CASE("Address error: odd PC", "[exception][address_error]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0x4E71);
    cpu.registers.set(REG_PC, SIZE_LONG, 0x401);

    cpu.step();
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x4000);
    CHECK(cpu.bus.read(0x0FF2, SIZE_WORD) == 0x0016);
    CHECK(cpu.bus.read(0x0FF4, SIZE_LONG) == 0x401);
    CHECK(cpu.bus.read(0x0FFC, SIZE_LONG) == 0x401);
}

TEST_CASE("Address error: double fault halts", "[exception][address_error]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0x3010); // move.w (A0), D0
    cpu.registers.set(REG_A7, SIZE_LONG, 0x1001);
    cpu.registers.set(REG_A0, SIZE_LONG, 0x2001);

    cpu.step();
    CHECK(cpu.halted == true);
    CHECK(cpu.address_error.pending == false);

    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    cpu.step();
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == pc);
}

TEST_CASE("Address error: interrupt with odd SSP halts", "[exception][address_error]") {
    auto cpu = make_cpu();
    setup_cpu(cpu, 0x4E71); // nop
    cpu.registers.set(REG_A7, SIZE_LONG, 0x1001);

    cpu.interrupt(7);
    cpu.step();
    CHECK(cpu.halted == true);
}
