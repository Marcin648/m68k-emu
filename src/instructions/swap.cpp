#include "instructions/swap.hpp"
#include "helpers.hpp"
#include <stdexcept>

using namespace M68K;
using namespace INSTRUCTION;

Swap::Swap(uint16_t opcode) : Instruction(opcode) {
    uint16_t data_reg_part = (opcode >> 0) & 0x7;
    this->data_reg = get_register_type(0, data_reg_part);
}

void Swap::execute(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    uint32_t data = cpu.registers.get(this->data_reg, SIZE_LONG);
    uint32_t result = (data << 16) | (data >> 16);
    cpu.registers.set(this->data_reg, SIZE_LONG, result);

    cpu.registers.set(SR_FLAG_NEGATIVE, IS_NEGATIVE(result, SIZE_LONG));
    cpu.registers.set(SR_FLAG_ZERO, IS_ZERO(result, SIZE_LONG));
    cpu.registers.set(SR_FLAG_OVERFLOW, false);
    cpu.registers.set(SR_FLAG_CARRY, false);
}

std::string Swap::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    std::ostringstream output;
    output << "swap " << DISASSEMBLER::reg(this->data_reg);
    return output.str();
}

std::unique_ptr<INSTRUCTION::Instruction> Swap::create(uint16_t opcode) {
    return std::make_unique<Swap>(opcode);
}
