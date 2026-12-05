#pragma once
#include "bus.hpp"
#include "helpers.hpp"
#include "registers.hpp"

#include <string>

namespace M68K {
    class InstructionDecoder;

    // Word/long access to an odd address, detected before the bus cycle.
    // The instruction runs to its end and step() handles the fault once.
    // I not like this, but we have to track address errors some way.
    struct AddressError {
        bool pending = false;
        bool read = false;
        uint32_t address = 0;
    };

    class CPU {
    private:
        const InstructionDecoder* decoder;

        bool take_interrupt();

    public:
        Bus bus = Bus();
        Registers registers = Registers();
        AddressError address_error = AddressError();

        bool stopped = false;
        bool halted = false;
        bool trace_pending = false;
        uint8_t interrupt_level = 0;

        CPU();

        // This probably should be handled by the bus, but the CPU tracks address errors itself.
        uint32_t read(uint32_t address, DataSize size) {
            if ((size != SIZE_BYTE) && (address & 1)) [[unlikely]] {
                this->set_address_error(address, true);
                return 0;
            }
            return this->bus.read(address, size);
        }

        // This too...
        void write(uint32_t address, DataSize size, uint32_t data) {
            if ((size != SIZE_BYTE) && (address & 1)) [[unlikely]] {
                this->set_address_error(address, false);
                return;
            }
            this->bus.write(address, size, data);
        }

        void set_address_error(uint32_t address, bool read) {
            if (!this->address_error.pending) {
                this->address_error = {true, read, MASK_ADDR(address)};
            }
        }

        void step();
        void reset();
        void interrupt(uint8_t level);
        bool load_elf(const std::string& filename);

        uint32_t stack_pop(DataSize size);
        void stack_push(DataSize size, uint32_t data);
        void exception(uint8_t vector);
        void address_error_exception(bool instruction, uint16_t opcode);
        bool require_supervisor();
        uint32_t get_control_address(AddressingMode mode, RegisterType reg, DataSize size);
        uint32_t get_data(AddressingMode mode, RegisterType reg, DataSize size);
        uint32_t get_data_silent(AddressingMode mode, RegisterType reg, DataSize size);
        void set_data(AddressingMode mode, RegisterType reg, DataSize size, uint32_t data);
        bool check_condition(Condition cond);

        void debug_print();
    };
}
