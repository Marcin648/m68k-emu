#include "instructions/rts.hpp"
#include "helpers.hpp"
#include <stdexcept>

using namespace M68K;
using namespace INSTRUCTION;

Rts::Rts(uint16_t opcode) : Instruction(opcode) {
    ;
}

void Rts::execute(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    //cpu.registers.set(REG_PC, SIZE_LONG, pc);

    uint32_t return_addr = cpu.stack_pop(SIZE_LONG);
    cpu.registers.set(REG_PC, SIZE_LONG, return_addr);
}

std::string Rts::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
    return "rts";
}

std::unique_ptr<INSTRUCTION::Instruction> Rts::create(uint16_t opcode) {
    return std::make_unique<Rts>(opcode);
}
