#include "instructions/rte.hpp"

using namespace M68K;
using namespace INSTRUCTION;

void Rte::execute(CPU& cpu) const {
    if (!cpu.require_supervisor()) {
        return;
    }

    uint32_t sr = cpu.stack_pop(SIZE_WORD);
    uint32_t pc = cpu.stack_pop(SIZE_LONG);
    cpu.registers.set(REG_SR, SIZE_WORD, sr);
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
}

std::string Rte::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
    return "rte";
}

std::unique_ptr<INSTRUCTION::Instruction> Rte::create(uint16_t opcode) {
    return std::make_unique<Rte>(opcode);
}
