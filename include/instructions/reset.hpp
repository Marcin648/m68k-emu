#pragma once
#include "instruction.hpp"
#include <memory>

namespace M68K {
    namespace INSTRUCTION {
        class Reset : public Instruction {
        public:
            Reset(uint16_t opcode) : Instruction(opcode) {};
            void execute(CPU& cpu) const override;
            std::string disassembly(CPU& cpu) const override;

            static std::unique_ptr<INSTRUCTION::Instruction> create(uint16_t opcode);
        };
    }
}
