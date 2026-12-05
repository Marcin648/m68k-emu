#pragma once
#include "instruction.hpp"
#include <memory>

namespace M68K {
    namespace INSTRUCTION {
        class MoveUsp : public Instruction {
        private:
            RegisterType addr_reg = REG_A0;
            bool to_addr_reg = false;

        public:
            MoveUsp(uint16_t opcode);
            void execute(CPU& cpu) const override;
            std::string disassembly(CPU& cpu) const override;

            static std::unique_ptr<INSTRUCTION::Instruction> create(uint16_t opcode);
        };
    }
}
