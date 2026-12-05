#include "instructions/bcc.hpp"
#include "helpers.hpp"
#include <stdexcept>

using namespace M68K;
using namespace INSTRUCTION;

Bcc::Bcc(uint16_t opcode) : Instruction(opcode) {
    uint16_t cond_part = (opcode >> 8) & 0xF;

    this->condition = get_condition(cond_part);
    this->displacement_8 = (opcode >> 0) & 0xFF;

    switch (this->displacement_8) {
        case 0x00: this->data_size = SIZE_WORD; break;
        case 0xFF: this->data_size = SIZE_LONG; break;
        default: this->data_size = SIZE_BYTE; break;
    }
}

void Bcc::execute(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    int32_t displacement = 0;

    switch (this->data_size) {
        case SIZE_BYTE: {
            displacement = static_cast<int8_t>(this->displacement_8);
            break;
        }
        case SIZE_WORD: {
            displacement = static_cast<int16_t>(cpu.get_data(ADDR_MODE_IMMEDIATE, REG_D0, this->data_size));
            break;
        }
        case SIZE_LONG: {
            displacement = static_cast<int32_t>(cpu.get_data(ADDR_MODE_IMMEDIATE, REG_D0, this->data_size));
            break;
        }
    }

    switch (this->condition) {
        case COND_TRUE: { // BRA
            pc += displacement;
            cpu.registers.set(REG_PC, SIZE_LONG, pc);
            break;
        }

        case COND_FALSE: { // BSR
            cpu.stack_push(SIZE_LONG, cpu.registers.get(REG_PC, SIZE_LONG));
            pc += displacement;
            cpu.registers.set(REG_PC, SIZE_LONG, pc);
            break;
        }

        default: { //Bcc
            bool cond_result = cpu.check_condition(this->condition);
            if (cond_result) {
                pc += displacement;
                cpu.registers.set(REG_PC, SIZE_LONG, pc);
            }
        }
    }
}

std::string Bcc::disassembly(CPU& cpu) const {
    uint32_t pc = cpu.registers.get(REG_PC, SIZE_LONG);
    pc += SIZE_WORD;
    cpu.registers.set(REG_PC, SIZE_LONG, pc);

    int32_t displacement = 0;
    switch (this->data_size) {
        case SIZE_BYTE: {
            displacement = static_cast<int8_t>(this->displacement_8);
            break;
        }
        case SIZE_WORD: {
            displacement = static_cast<int16_t>(cpu.get_data(ADDR_MODE_IMMEDIATE, REG_D0, this->data_size));
            break;
        }
        case SIZE_LONG: {
            displacement = static_cast<int32_t>(cpu.get_data(ADDR_MODE_IMMEDIATE, REG_D0, this->data_size));
            break;
        }
    }

    std::ostringstream output;
    switch (this->condition) {
        case COND_TRUE: { // BRA
            output << "bra";
            break;
        }

        case COND_FALSE: { // BSR
            output << "bsr";
            break;
        }

        default: { //Bcc
            output << "b" << DISASSEMBLER::condition_suffix(this->condition);
            break;
        }
    }

    output << " $" << std::hex << (pc + displacement);
    return output.str();
}

std::unique_ptr<INSTRUCTION::Instruction> Bcc::create(uint16_t opcode) {
    return std::make_unique<Bcc>(opcode);
}
