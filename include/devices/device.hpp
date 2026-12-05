#pragma once
#include <cstdint>
#include <span>

#include "defines.hpp"

namespace M68K {
    namespace DEVICE {
        class Device {
        public:
            virtual ~Device() = default;

            virtual uint32_t size() const = 0;
            virtual uint32_t read(uint32_t address, DataSize size) = 0;
            virtual void write(uint32_t address, DataSize size, uint32_t data) = 0;

            virtual bool load(uint32_t, std::span<const uint8_t>) { return false; }
        };
    }
}
