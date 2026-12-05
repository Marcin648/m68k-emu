#include "instructions/reset.hpp"

using namespace M68K;
using namespace INSTRUCTION;

void Reset::execute(CPU& cpu) const {
    if (!cpu.require_supervisor()) {
        return;
    }

    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
}

std::string Reset::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
    return "reset";
}

std::unique_ptr<INSTRUCTION::Instruction> Reset::create(uint16_t opcode) {
    return std::make_unique<Reset>(opcode);
}
