#include <catch2/catch_test_macros.hpp>

#include "m68k.hpp"
#include "test_helpers.hpp"
#include "bus.hpp"
#include "helpers.hpp"

using namespace M68K;

TEST_CASE("Scc: svs D0 (V set)", "[instruction][scc]") {
    uint32_t return_data;
    auto state = make_state();

    auto instruction = INSTRUCTION::Scc::create(0x59C0); // svs D0

    state.registers.set(REG_D0, SIZE_BYTE, 0x00);
    state.registers.set(SR_FLAG_OVERFLOW, true);

    instruction.get()->execute(state);
    return_data = state.registers.get(REG_D0, SIZE_BYTE);
    CHECK(return_data == 0xFF);
}

TEST_CASE("Scc: svs D0 (V clear)", "[instruction][scc]") {
    uint32_t return_data;
    auto state = make_state();

    auto instruction = INSTRUCTION::Scc::create(0x59C0); // svs D0

    state.registers.set(REG_D0, SIZE_BYTE, 0xFF);
    state.registers.set(SR_FLAG_OVERFLOW, false);

    instruction.get()->execute(state);
    return_data = state.registers.get(REG_D0, SIZE_BYTE);
    CHECK(return_data == 0x00);
}
