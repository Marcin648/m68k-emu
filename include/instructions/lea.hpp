#pragma once
#include "instruction.hpp"
#include <memory>

namespace M68K {
    namespace INSTRUCTION {
        class Lea : public Instruction {
        private:
            AddressingMode src_mode = ADDR_MODE_INDIRECT;
            RegisterType src_reg = REG_D0;
            RegisterType addr_reg = REG_A0;

            DataSize data_size = SIZE_LONG;

        public:
            Lea(uint16_t opcode);
            void execute(CPU& cpu) const override;
            std::string disassembly(CPU& cpu) const override;

            static std::unique_ptr<INSTRUCTION::Instruction> create(uint16_t opcode);
        };
    }
}
