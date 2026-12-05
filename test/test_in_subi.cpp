#include <catch2/catch_test_macros.hpp>

#include "m68k.hpp"
#include "bus.hpp"
#include "helpers.hpp"
#include "test_helpers.hpp"

using namespace M68K;

TEST_CASE("SUBI: subi.w #$0001, D0", "[instruction][subi]") {
    auto instruction = INSTRUCTION::Subi::create(0x0440); // subi.w #$0001, D0
    auto state = make_state();

    state.registers.set(REG_D0, DataSize::SIZE_LONG, 0x8000);

    state.bus.write(0, DataSize::SIZE_WORD, 0x0440); // opcode
    state.bus.write(2, DataSize::SIZE_WORD, 0x0001); // imm

    instruction.get()->execute(state);
    uint32_t return_data = state.registers.get(REG_D0, DataSize::SIZE_WORD);
    CHECK(return_data == 0x7FFF);

    bool flag_extend = state.registers.get(SR_FLAG_EXTEND);
    bool flag_negative = state.registers.get(SR_FLAG_NEGATIVE);
    bool flag_zero = state.registers.get(SR_FLAG_ZERO);
    bool flag_overflow = state.registers.get(SR_FLAG_OVERFLOW);
    bool flag_carry = state.registers.get(SR_FLAG_CARRY);

    CHECK(flag_extend == false);
    CHECK(flag_negative == false);
    CHECK(flag_zero == false);
    CHECK(flag_overflow == true); // -32768 - 1 overflows
    CHECK(flag_carry == false);
}

TEST_CASE("SUBI: subi.l #1, D0 (borrow)", "[instruction][subi]") {
    auto instruction = INSTRUCTION::Subi::create(0x0480);
    auto state = make_state();
    state.bus.write(0, SIZE_WORD, 0x0480);
    state.bus.write(2, SIZE_LONG, 0x00000001);
    state.registers.set(REG_D0, SIZE_LONG, 0x00000000);

    instruction.get()->execute(state);
    CHECK(state.registers.get(REG_D0, SIZE_LONG) == 0xFFFFFFFF);
    CHECK(state.registers.get(REG_PC, SIZE_LONG) == 6);
    check_flags(state, true, true, false, false, true);
}
