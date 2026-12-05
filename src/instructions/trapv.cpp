#include "instructions/trapv.hpp"

using namespace M68K;
using namespace INSTRUCTION;

void Trapv::execute(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    if (cpu.registers.get(SR_FLAG_OVERFLOW)) {
        cpu.exception(VECTOR_TRAPV);
    }
}

std::string Trapv::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);
    return "trapv";
}

std::unique_ptr<INSTRUCTION::Instruction> Trapv::create(uint16_t opcode) {
    return std::make_unique<Trapv>(opcode);
}
