#include "instructions/nop.hpp"
#include "helpers.hpp"
#include <stdexcept>

using namespace M68K;
using namespace INSTRUCTION;

Nop::Nop(uint16_t opcode) : Instruction(opcode) {
    ;
}

void Nop::execute(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
}

std::string Nop::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
    return "nop";
}


std::unique_ptr<INSTRUCTION::Instruction> Nop::create(uint16_t opcode) {
    return std::make_unique<Nop>(opcode);
}
