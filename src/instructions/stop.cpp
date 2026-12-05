#include "instructions/stop.hpp"

using namespace M68K;
using namespace INSTRUCTION;

void Stop::execute(CPU& cpu) const {
    if (!cpu.require_supervisor()) {
        return;
    }

    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    uint32_t sr = cpu.get_data(ADDR_MODE_IMMEDIATE, REG_D0, SIZE_WORD);
    cpu.registers.set(REG_SR, SIZE_WORD, sr);
    cpu.stopped = true;
}

std::string Stop::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    std::ostringstream output;
    output << "stop " << DISASSEMBLER::effective_address(ADDR_MODE_IMMEDIATE, REG_D0, SIZE_WORD, cpu);
    return output.str();
}

std::unique_ptr<INSTRUCTION::Instruction> Stop::create(uint16_t opcode) {
    return std::make_unique<Stop>(opcode);
}
