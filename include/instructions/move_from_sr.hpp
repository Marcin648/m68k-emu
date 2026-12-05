#pragma once
#include "instruction.hpp"
#include <memory>

namespace M68K {
    namespace INSTRUCTION {
        class MoveFromSR : public Instruction {
        private:
            AddressingMode dest_mode = ADDR_MODE_UNKNOWN;
            RegisterType dest_reg = REG_D0;

        public:
            MoveFromSR(uint16_t opcode);
            void execute(CPU& cpu) const override;
            std::string disassembly(CPU& cpu) const override;

            static std::unique_ptr<INSTRUCTION::Instruction> create(uint16_t opcode);
        };
    }
}
