#include "instructions/unlk.hpp"
#include "helpers.hpp"
#include <stdexcept>

using namespace M68K;
using namespace INSTRUCTION;

Unlk::Unlk(uint16_t opcode) : Instruction(opcode) {
    uint16_t addr_reg_part = (opcode >> 0) & 0x7;
    this->addr_reg = get_register_type(1, addr_reg_part);
}

void Unlk::execute(CPU& cpu) const {
    uint32_t pc;
    uint32_t addr_data;

    pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    addr_data = cpu.registers.get(this->addr_reg, SIZE_LONG);
    cpu.registers.set(REG_USP, SIZE_LONG, addr_data);

    addr_data = cpu.stack_pop(SIZE_LONG);
    cpu.registers.set(this->addr_reg, SIZE_LONG, addr_data);
}

std::string Unlk::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    std::ostringstream output;
    output << "unlk " << DISASSEMBLER::reg(this->addr_reg);
    return output.str();
}

std::unique_ptr<INSTRUCTION::Instruction> Unlk::create(uint16_t opcode) {
    return std::make_unique<Unlk>(opcode);
}
