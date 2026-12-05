#include "cpu.hpp"
#include "helpers.hpp"
#include "instruction_decoder.hpp"
#include "instructions/instruction.hpp"
#include "elfio/elfio.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

using namespace M68K;
using namespace INSTRUCTION;

CPU::CPU() : decoder(&InstructionDecoder::shared()) {}

void CPU::step() {
    if (this->interrupt_level || this->stopped || this->halted) [[unlikely]] {
        if (this->halted) {
            return;
        }
        if (this->take_interrupt()) {
            this->halted = this->address_error.pending;
            return;
        }
        if (this->stopped) {
            return;
        }
    }

    bool trace = this->registers.get(SR_FLAG_TRACE);
    if (trace) [[unlikely]] {
        this->trace_pending = true;
    }

    uint32_t pc = this->registers.get(REG_PC);
    uint16_t opcode = this->read(pc, SIZE_WORD);
    if (this->address_error.pending) [[unlikely]] {
        this->address_error_exception(true, 0);
        return;
    }

    this->decoder->decode(opcode)->execute(*this);

    if (this->address_error.pending) [[unlikely]] {
        this->address_error_exception(false, opcode);
        return;
    }

    if (trace && this->trace_pending) [[unlikely]] {
        this->trace_pending = false;
        this->exception(VECTOR_TRACE);
        this->halted = this->address_error.pending;
    }
}

bool CPU::take_interrupt() {
    uint8_t level = this->interrupt_level;
    uint32_t mask = (this->registers.get(REG_SR, SIZE_WORD) & SR_INTERRUPT_MASK) >> SR_INTERRUPT_SHIFT;
    if ((level == 0) || ((level != 7) && (level <= mask))) {
        return false;
    }

    this->interrupt_level = 0;
    this->exception(VECTOR_AUTOVECTOR + level);
    uint32_t sr = this->registers.get(REG_SR, SIZE_WORD) & ~SR_INTERRUPT_MASK;
    this->registers.set(REG_SR, SIZE_WORD, sr | (level << SR_INTERRUPT_SHIFT));
    return true;
}

void CPU::reset() {
    this->registers.set(REG_SR, SIZE_WORD, SR_RESET);
    this->registers.set_ssp(this->read(VECTOR_RESET_SSP * 4, SIZE_LONG));
    this->registers.set(REG_PC, SIZE_LONG, this->read(VECTOR_RESET_PC * 4, SIZE_LONG));
    this->stopped = false;
    this->halted = false;
    this->trace_pending = false;
    this->interrupt_level = 0;
}

void CPU::interrupt(uint8_t level) {
    this->interrupt_level = level & 0x7;
}

bool CPU::load_elf(const std::string& file_name) {
    ELFIO::elfio elf_reader;
    if (!elf_reader.load(file_name)) {
        return false;
    }

    if (
        (elf_reader.get_class() != ELFIO::ELFCLASS32) ||
        (elf_reader.get_encoding() != ELFIO::ELFDATA2MSB) ||
        (elf_reader.get_type() != ELFIO::ET_EXEC) ||
        (elf_reader.get_machine() != ELFIO::EM_68K)
    ) {
        return false;
    }

    // Keep the bus (memory map) intact, reset only the CPU core.
    this->registers = Registers();
    this->address_error = AddressError();
    this->stopped = false;
    this->halted = false;
    this->trace_pending = false;
    this->interrupt_level = 0;

    for (const auto& segment : elf_reader.segments) {
        if (segment->get_type() != ELFIO::PT_LOAD) {
            continue;
        }
        std::vector<uint8_t> image(segment->get_memory_size(), 0); // tail stays zero (.bss)
        const auto* data = reinterpret_cast<const uint8_t*>(segment->get_data());
        std::size_t file_size = std::min<std::size_t>(segment->get_file_size(), image.size());
        if (data != nullptr) {
            std::copy_n(data, file_size, image.begin());
        }
        if (!this->bus.load(static_cast<uint32_t>(segment->get_physical_address()), image)) {
            return false;
        }
    }

    // Stack starts at the end of the highest mapped region.
    const auto& regions = this->bus.get_regions();
    uint32_t stack_top = regions.empty() ? 0 : regions.back().end;

    this->registers.set_ssp(stack_top);
    this->registers.set(REG_PC, SIZE_LONG, static_cast<uint32_t>(elf_reader.get_entry()));
    return true;
}

uint32_t CPU::stack_pop(DataSize size) {
    uint32_t stack_ptr = this->registers.get(REG_USP, SIZE_LONG);
    uint32_t data = this->read(stack_ptr, size);
    stack_ptr += static_cast<uint32_t>(size);
    this->registers.set(REG_USP, SIZE_LONG, stack_ptr);
    return data;
}

void CPU::stack_push(DataSize size, uint32_t data) {
    uint32_t stack_ptr = this->registers.get(REG_USP, SIZE_LONG);
    stack_ptr -= static_cast<uint32_t>(size);
    this->registers.set(REG_USP, SIZE_LONG, stack_ptr);
    this->write(stack_ptr, size, data);
}

void CPU::exception(uint8_t vector) {
    uint32_t sr = this->registers.get(REG_SR, SIZE_WORD);
    uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
    this->registers.set(SR_FLAG_SUPERVISOR, true);
    this->registers.set(SR_FLAG_TRACE, false);
    this->stack_push(SIZE_LONG, pc);
    this->stack_push(SIZE_WORD, sr);
    this->registers.set(REG_PC, SIZE_LONG, this->read(vector * 4, SIZE_LONG));
    this->stopped = false;

    switch (vector) {
        case VECTOR_ILLEGAL:
        case VECTOR_PRIVILEGE_VIOLATION:
        case VECTOR_LINE_A:
        case VECTOR_LINE_F: {
            this->trace_pending = false;
            break;
        }
    }
}

void CPU::address_error_exception(bool instruction, uint16_t opcode) {
    AddressError error = this->address_error;
    this->address_error = AddressError();

    uint32_t sr = this->registers.get(REG_SR, SIZE_WORD);
    uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
    uint32_t function_code = ((sr & SR_FLAG_SUPERVISOR) ? 4 : 0) | (instruction ? 2 : 1);
    uint32_t status = (error.read ? 0x10 : 0) | (instruction ? 0 : 0x08) | function_code;

    this->registers.set(SR_FLAG_SUPERVISOR, true);
    this->registers.set(SR_FLAG_TRACE, false);
    this->stack_push(SIZE_LONG, pc);
    this->stack_push(SIZE_WORD, sr);
    this->stack_push(SIZE_WORD, opcode);
    this->stack_push(SIZE_LONG, error.address);
    this->stack_push(SIZE_WORD, status);
    this->registers.set(REG_PC, SIZE_LONG, this->read(VECTOR_ADDRESS_ERROR * 4, SIZE_LONG));
    this->stopped = false;
    this->trace_pending = false;

    if (this->address_error.pending) {
        this->address_error = AddressError();
        this->halted = true;
    }
}

bool CPU::require_supervisor() {
    if (this->registers.get(SR_FLAG_SUPERVISOR)) {
        return true;
    }
    this->exception(VECTOR_PRIVILEGE_VIOLATION);
    return false;
}

uint32_t CPU::get_control_address(AddressingMode mode, RegisterType reg, DataSize size) {
    uint32_t addr = 0;
    switch (mode) {
        case ADDR_MODE_INDIRECT: {
            addr = this->registers.get(reg, SIZE_LONG);
            break;
        }
        case ADDR_MODE_INDIRECT_DISPLACEMENT: {
            addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            int16_t offset = this->read(pc, SIZE_WORD);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            addr += offset;
            break;
        }
        case ADDR_MODE_INDIRECT_INDEX: {
            addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint16_t ext_word = this->read(pc, SIZE_WORD);
            RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
            DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
            int8_t ext_offset = ext_word & 0xFF;
            int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

            if (ext_reg_size == SIZE_WORD) {
                ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
            }

            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            addr += ext_reg_offset + ext_offset;
            break;
        }
        case ADDR_MODE_PC_DISPLACEMENT: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            int16_t offset = this->read(pc, SIZE_WORD);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            addr = pc + offset;
            break;
        }
        case ADDR_MODE_PC_INDEX: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint16_t ext_word = this->read(pc, SIZE_WORD);
            RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
            DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
            int8_t ext_offset = ext_word & 0xFF;
            int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

            if (ext_reg_size == SIZE_WORD) {
                ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
            }

            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            addr = pc + ext_reg_offset + ext_offset;
            break;
        }
        case ADDR_MODE_ABS_WORD: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            addr = this->read(pc, SIZE_WORD);
            break;
        }
        case ADDR_MODE_ABS_LONG: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_LONG);
            addr = this->read(pc, SIZE_LONG);
            break;
        }
        case ADDR_MODE_IMMEDIATE:
        case ADDR_MODE_INDIRECT_POSTINCREMENT:
        case ADDR_MODE_INDIRECT_PREDECREMENT:
        case ADDR_MODE_DIRECT_ADDR:
        case ADDR_MODE_DIRECT_DATA:
        case ADDR_MODE_UNKNOWN: {
            break;
        }
    }
    return addr;
}

uint32_t CPU::get_data(AddressingMode mode, RegisterType reg, DataSize size) {
    uint32_t data = 0;
    switch (mode) {
        case ADDR_MODE_DIRECT_ADDR:
        case ADDR_MODE_DIRECT_DATA: {
            data = this->registers.get(reg, size);
            break;
        }
        case ADDR_MODE_INDIRECT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_INDIRECT_POSTINCREMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            data = this->read(addr, size);
            addr += size;
            this->registers.set(reg, SIZE_LONG, addr);
            break;
        }
        case ADDR_MODE_INDIRECT_PREDECREMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            addr -= size;
            data = this->read(addr, size);
            this->registers.set(reg, SIZE_LONG, addr);
            break;
        }
        case ADDR_MODE_INDIRECT_DISPLACEMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            int16_t offset = this->read(pc, SIZE_WORD);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            data = this->read(addr + offset, size);
            break;
        }
        case ADDR_MODE_INDIRECT_INDEX: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint16_t ext_word = this->read(pc, SIZE_WORD);
            RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
            DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
            int8_t ext_offset = ext_word & 0xFF;
            int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

            if (ext_reg_size == SIZE_WORD) {
                ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
            }

            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            data = this->read(addr + ext_reg_offset + ext_offset, size);
            break;
        }
        case ADDR_MODE_PC_DISPLACEMENT: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            int16_t offset = this->read(pc, SIZE_WORD);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            data = this->read(pc + offset, size);
            break;
        }
        case ADDR_MODE_PC_INDEX: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint16_t ext_word = this->read(pc, SIZE_WORD);
            RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
            DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
            int8_t ext_offset = ext_word & 0xFF;
            int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

            if (ext_reg_size == SIZE_WORD) {
                ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
            }

            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            data = this->read(pc + ext_reg_offset + ext_offset, size);
            break;
        }
        case ADDR_MODE_ABS_WORD: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t addr = this->read(pc, SIZE_WORD);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_ABS_LONG: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t addr = this->read(pc, SIZE_LONG);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_LONG);
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_IMMEDIATE: {
            DataSize memory_size = (size == SIZE_LONG ? SIZE_LONG : SIZE_WORD);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t value = this->read(pc, memory_size);
            this->registers.set(REG_PC, SIZE_LONG, pc + memory_size);
            data = (size == SIZE_BYTE ? MASK_8(value) : value);
            break;
        }
        case ADDR_MODE_UNKNOWN: {
            break;
        }
    }
    return data;
}

uint32_t CPU::get_data_silent(AddressingMode mode, RegisterType reg, DataSize size) {
    uint32_t data = 0;
    switch (mode) {
        case ADDR_MODE_DIRECT_ADDR:
        case ADDR_MODE_DIRECT_DATA: {
            data = this->registers.get(reg, size);
            break;
        }
        case ADDR_MODE_INDIRECT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_INDIRECT_POSTINCREMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_INDIRECT_PREDECREMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            addr -= size;
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_INDIRECT_DISPLACEMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            int16_t offset = this->read(pc, SIZE_WORD);
            data = this->read(addr + offset, size);
            break;
        }
        case ADDR_MODE_INDIRECT_INDEX: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint16_t ext_word = this->read(pc, SIZE_WORD);
            RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
            DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
            int8_t ext_offset = ext_word & 0xFF;
            int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

            if (ext_reg_size == SIZE_WORD) {
                ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
            }

            data = this->read(addr + ext_reg_offset + ext_offset, size);
            break;
        }
        case ADDR_MODE_PC_DISPLACEMENT: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            int16_t offset = this->read(pc, SIZE_WORD);
            data = this->read(pc + offset, size);
            break;
        }
        case ADDR_MODE_PC_INDEX: { // TODO
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint16_t ext_word = this->read(pc, SIZE_WORD);
            RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
            DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
            int8_t ext_offset = ext_word & 0xFF;
            int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

            if (ext_reg_size == SIZE_WORD) {
                ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
            }

            data = this->read(pc + ext_reg_offset + ext_offset, size);
            break;
        }
        case ADDR_MODE_ABS_WORD: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t addr = this->read(pc, SIZE_WORD);
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_ABS_LONG: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t addr = this->read(pc, SIZE_LONG);
            data = this->read(addr, size);
            break;
        }
        case ADDR_MODE_IMMEDIATE: {
            DataSize memory_size = (size == SIZE_LONG ? SIZE_LONG : SIZE_WORD);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t value = this->read(pc, memory_size);
            data = (size == SIZE_BYTE ? MASK_8(value) : value);
            break;
        }
        case ADDR_MODE_UNKNOWN: {
            break;
        }
    }
    return data;
}

void CPU::set_data(AddressingMode mode, RegisterType reg, DataSize size, uint32_t data) {
    switch (mode) {
        case ADDR_MODE_DIRECT_ADDR:
        case ADDR_MODE_DIRECT_DATA: {
            this->registers.set(reg, size, data);
            break;
        }
        case ADDR_MODE_INDIRECT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            this->write(addr, size, data);
            break;
        }
        case ADDR_MODE_INDIRECT_POSTINCREMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            this->write(addr, size, data);
            addr += size;
            this->registers.set(reg, SIZE_LONG, addr);
            break;
        }
        case ADDR_MODE_INDIRECT_PREDECREMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            addr -= size;
            this->write(addr, size, data);
            this->registers.set(reg, SIZE_LONG, addr);
            break;
        }
        case ADDR_MODE_INDIRECT_DISPLACEMENT: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            int16_t offset = this->read(pc, SIZE_WORD);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            this->write(addr + offset, size, data);
            break;
        }
        case ADDR_MODE_INDIRECT_INDEX: {
            uint32_t addr = this->registers.get(reg, SIZE_LONG);
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint16_t ext_word = this->read(pc, SIZE_WORD);
            RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
            DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
            int8_t ext_offset = ext_word & 0xFF;
            int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

            if (ext_reg_size == SIZE_WORD) {
                ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
            }

            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            this->write(addr + ext_reg_offset + ext_offset, size, data);
            break;
        }
        // case ADDR_MODE_PC_DISPLACEMENT: { // read-only
        //     uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
        //     int16_t offset = this->read(pc, SIZE_WORD);
        //     this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
        //     this->write(pc + offset, size, data);
        //     break;
        // }
        // case ADDR_MODE_PC_INDEX: { // read-only
        //     uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
        //     uint16_t ext_word = this->read(pc, SIZE_WORD);
        //     RegisterType ext_reg = Instruction::get_register_type((ext_word & 0x8000), (ext_word >> 12) & 0x7);
        //     DataSize ext_reg_size = ((ext_word >> 11) & 0x1) ? SIZE_LONG : SIZE_WORD;
        //     int8_t ext_offset = ext_word & 0xFF;
        //     int32_t ext_reg_offset = this->registers.get(ext_reg, ext_reg_size);

        //     if(ext_reg_size == SIZE_WORD){
        //         ext_reg_offset = static_cast<int16_t>(ext_reg_offset);
        //     }

        //     this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
        //     this->write(pc + ext_reg_offset + ext_offset, size, data);
        //     break;
        // }
        case ADDR_MODE_ABS_WORD: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t addr = this->read(pc, SIZE_WORD);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_WORD);
            this->write(addr, size, data);
            break;
        }
        case ADDR_MODE_ABS_LONG: {
            uint32_t pc = this->registers.get(REG_PC, SIZE_LONG);
            uint32_t addr = this->read(pc, SIZE_LONG);
            this->registers.set(REG_PC, SIZE_LONG, pc + SIZE_LONG);
            this->write(addr, size, data);
            break;
        }
        case ADDR_MODE_PC_DISPLACEMENT:
        case ADDR_MODE_PC_INDEX:
        case ADDR_MODE_IMMEDIATE:
        case ADDR_MODE_UNKNOWN: {
            break;
        }
    }
}

bool CPU::check_condition(Condition cond) {
    //bool flag_extend = this->registers.get(SR_FLAG_EXTEND);
    bool flag_negative = this->registers.get(SR_FLAG_NEGATIVE);
    bool flag_zero = this->registers.get(SR_FLAG_ZERO);
    bool flag_overflow = this->registers.get(SR_FLAG_OVERFLOW);
    bool flag_carry = this->registers.get(SR_FLAG_CARRY);

    switch (cond) {
        case COND_TRUE: return true;
        case COND_FALSE: return false;
        case COND_HIGHER: return !flag_carry && !flag_zero;
        case COND_LOWER_SAME: return flag_carry || flag_zero;
        case COND_CARRY_CLEAR: return !flag_carry;
        case COND_CARRY_SET: return flag_carry;
        case COND_NOT_EQUAL: return !flag_zero;
        case COND_EQUAL: return flag_zero;
        case COND_OVERFLOW_CLEAR: return !flag_overflow;
        case COND_OVERFLOW_SET: return flag_overflow;
        case COND_PLUS: return !flag_negative;
        case COND_MINUS: return flag_negative;
        case COND_GREATER_EQUAL: return (flag_negative && flag_overflow) || (!flag_negative && !flag_overflow);
        case COND_LESS_THAN: return (flag_negative && !flag_overflow) || (!flag_negative && flag_overflow);
        case COND_GREATER_THAN: return (flag_negative && flag_overflow && !flag_zero) || (!flag_negative && !flag_overflow && !flag_zero);
        case COND_LESS_EQUAL: return (flag_negative && !flag_overflow) || ((!flag_negative && flag_overflow) || flag_zero);
    }
    return false;
}

void CPU::debug_print() {
    puts("CPU state:");
    for (size_t i = 0; i < 8; i++) {
        printf("D%zu: 0x%08X\n", i, this->registers.get(static_cast<RegisterType>(i), SIZE_LONG));
    }
    for (size_t i = 0; i < 8; i++) {
        printf("A%zu: 0x%08X\n", i, this->registers.get(static_cast<RegisterType>(i + 8), SIZE_LONG));
    }
    printf("USP: 0x%08X\n", this->registers.get_usp());
    printf("SSP: 0x%08X\n", this->registers.get_ssp());
    printf("PC: 0x%08X\n", this->registers.get(REG_PC, SIZE_LONG));
    printf("SR: 0x%04X\n", this->registers.get(REG_SR, SIZE_WORD));

    printf("E: %d\n", this->registers.get(SR_FLAG_EXTEND));
    printf("N: %d\n", this->registers.get(SR_FLAG_NEGATIVE));
    printf("Z: %d\n", this->registers.get(SR_FLAG_ZERO));
    printf("O: %d\n", this->registers.get(SR_FLAG_OVERFLOW));
    printf("C: %d\n", this->registers.get(SR_FLAG_CARRY));
}
