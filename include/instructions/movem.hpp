#pragma once
#include "instruction.hpp"
#include <memory>

namespace M68K {
    namespace INSTRUCTION {
        class Movem : public Instruction {
        private:
            AddressingMode addr_mode = ADDR_MODE_UNKNOWN;
            RegisterType addr_reg = REG_D0;
            bool to_registers = false;

            DataSize data_size;

        public:
            Movem(uint16_t opcode);
            void execute(CPU& cpu) const override;
            std::string disassembly(CPU& cpu) const override;

            static std::unique_ptr<INSTRUCTION::Instruction> create(uint16_t opcode);
        };
    }
}
