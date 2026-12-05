#pragma once
#include <catch2/catch_test_macros.hpp>
#include "m68k.hpp"

// CPU with a flat 16 MB RAM at 0x000000, matching the classic test environment.
inline M68K::CPU make_cpu() {
    M68K::CPU cpu;
    cpu.bus.add<M68K::DEVICE::Memory>(0x000000, M68K::MEMORY_SIZE);
    return cpu;
}

inline M68K::CPU make_state() { return make_cpu(); }

inline void check_flags(M68K::CPU& state, bool x, bool n, bool z, bool v, bool c) {
    CHECK(state.registers.get(M68K::SR_FLAG_EXTEND) == x);
    CHECK(state.registers.get(M68K::SR_FLAG_NEGATIVE) == n);
    CHECK(state.registers.get(M68K::SR_FLAG_ZERO) == z);
    CHECK(state.registers.get(M68K::SR_FLAG_OVERFLOW) == v);
    CHECK(state.registers.get(M68K::SR_FLAG_CARRY) == c);
}

inline void check_privilege_violation(uint16_t opcode) {
    auto cpu = make_cpu();
    cpu.registers.set_ssp(0x1000);
    cpu.registers.set(M68K::REG_SR, M68K::SIZE_WORD, 0x0000);
    cpu.registers.set(M68K::REG_A7, M68K::SIZE_LONG, 0x2000);
    cpu.registers.set(M68K::REG_PC, M68K::SIZE_LONG, 0x600);
    cpu.bus.write(0x600, M68K::SIZE_WORD, opcode);
    cpu.bus.write(0x602, M68K::SIZE_WORD, 0x2700);
    cpu.bus.write(M68K::VECTOR_PRIVILEGE_VIOLATION * 4, M68K::SIZE_LONG, 0x4000);

    cpu.step();
    CHECK(cpu.registers.get(M68K::REG_PC, M68K::SIZE_LONG) == 0x4000);
    CHECK(cpu.registers.get(M68K::REG_SR, M68K::SIZE_WORD) == 0x2000);
    CHECK(cpu.registers.get_usp() == 0x2000);
    CHECK(cpu.registers.get_ssp() == 0x0FFA);
    CHECK(cpu.bus.read(0x0FFA, M68K::SIZE_WORD) == 0x0000);
    CHECK(cpu.bus.read(0x0FFC, M68K::SIZE_LONG) == 0x600);
}
