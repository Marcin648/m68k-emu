#pragma once
#include "instruction.hpp"
#include <memory>

namespace M68K {
    namespace INSTRUCTION {
        class Link : public Instruction {
        private:
            RegisterType addr_reg = REG_A0;
            DataSize data_size = SIZE_WORD;

        public:
            Link(uint16_t opcode);
            void execute(CPU& cpu) const override;
            std::string disassembly(CPU& cpu) const override;

            static std::unique_ptr<INSTRUCTION::Instruction> create(uint16_t opcode);
        };
    }
}
