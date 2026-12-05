#pragma once

#include <string>
#include <string_view>
#include <sstream>
#include "defines.hpp"
#include "registers.hpp"
#include "cpu.hpp"

namespace M68K {
    namespace DISASSEMBLER {
        std::string_view reg(RegisterType reg);
        std::string_view size_suffix(DataSize size);
        std::string effective_address(AddressingMode mode, RegisterType reg, DataSize size, CPU& cpu);
        std::string_view condition_suffix(Condition cond);
    }
}
