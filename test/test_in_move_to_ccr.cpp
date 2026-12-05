#include <catch2/catch_test_macros.hpp>

#include "m68k.hpp"
#include "bus.hpp"
#include "helpers.hpp"
#include "test_helpers.hpp"

using namespace M68K;
TEST_CASE("MOVE to CCR: move.w D0, ccr", "[instruction][move_to_ccr]") {
    auto instruction = INSTRUCTION::MoveToCCR::create(0x44C0);
    auto state = make_state();
    state.registers.set(REG_SR, SIZE_WORD, 0x2700);
    state.registers.set(REG_D0, SIZE_LONG, 0xFFFFFFFF);

    instruction.get()->execute(state);
    CHECK(state.registers.get(REG_SR, SIZE_WORD) == 0x271F);
    check_flags(state, true, true, true, true, true);
}

TEST_CASE("MOVE to CCR: move.w #$0004, ccr", "[instruction][move_to_ccr]") {
    auto instruction = INSTRUCTION::MoveToCCR::create(0x44FC);
    auto state = make_state();
    state.bus.write(0, SIZE_WORD, 0x44FC);
    state.bus.write(2, SIZE_WORD, 0x0004);
    state.registers.set(REG_SR, SIZE_WORD, 0x001F);

    instruction.get()->execute(state);
    CHECK(state.registers.get(REG_PC, SIZE_LONG) == 4);
    check_flags(state, false, false, true, false, false);
}

TEST_CASE("MOVE to CCR: validity and disassembly", "[instruction][move_to_ccr]") {
    CHECK(INSTRUCTION::MoveToCCR::create(0x44C8).get()->is_valid == false); // move.w A0, ccr
    CHECK(INSTRUCTION::MoveToCCR::create(0x44FA).get()->is_valid == true); // move.w d16(PC), ccr

    auto state = make_state();
    CHECK(INSTRUCTION::MoveToCCR::create(0x44C0).get()->disassembly(state) == "move.w d0, ccr");
}

TEST_CASE("MOVE to SR: move.w D0, sr", "[instruction][move_to_sr]") {
    auto instruction = INSTRUCTION::MoveToCCR::create(0x46C0);
    auto state = make_state();
    state.registers.set(REG_D0, SIZE_LONG, 0xFFFFFFFF);

    instruction.get()->execute(state);
    CHECK(state.registers.get(REG_SR, SIZE_WORD) == 0xA71F);
    CHECK(state.registers.get(REG_PC, SIZE_LONG) == 2);
}

TEST_CASE("MOVE to SR: move.w #$0004, sr (switch to user mode)", "[instruction][move_to_sr]") {
    auto instruction = INSTRUCTION::MoveToCCR::create(0x46FC);
    auto state = make_state();
    state.bus.write(2, SIZE_WORD, 0x0004);
    state.registers.set(REG_A7, SIZE_LONG, 0x1000);
    state.registers.set_usp(0x3000);

    instruction.get()->execute(state);
    CHECK(state.registers.get(REG_SR, SIZE_WORD) == 0x0004);
    CHECK(state.registers.get(REG_A7, SIZE_LONG) == 0x3000);
    CHECK(state.registers.get_ssp() == 0x1000);
    CHECK(state.registers.get(REG_PC, SIZE_LONG) == 4);
}

TEST_CASE("MOVE to SR: privilege violation", "[instruction][move_to_sr]") {
    check_privilege_violation(0x46FC);
}

TEST_CASE("MOVE to SR: disassembly", "[instruction][move_to_sr]") {
    auto state = make_state();
    CHECK(INSTRUCTION::MoveToCCR::create(0x46C1).get()->disassembly(state) == "move.w d1, sr");
}
