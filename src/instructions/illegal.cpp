#include "instructions/illegal.hpp"

using namespace M68K;
using namespace INSTRUCTION;

void Illegal::execute(CPU& cpu) const {
    switch (this->opcode >> 12) {
        case 0xA: cpu.exception(VECTOR_LINE_A); break;
        case 0xF: cpu.exception(VECTOR_LINE_F); break;
        default: cpu.exception(VECTOR_ILLEGAL); break;
    }
}

std::string Illegal::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
    return "illegal";
}

std::unique_ptr<INSTRUCTION::Instruction> Illegal::create(uint16_t opcode) {
    return std::make_unique<Illegal>(opcode);
}
