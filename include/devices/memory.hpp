#pragma once
#include "device.hpp"
#include <vector>

namespace M68K {
    namespace DEVICE {
        class Memory : public Device {
        private:
            std::vector<uint8_t> buffer;

        public:
            bool read_only = false;

            Memory(uint32_t size, bool read_only = false);
            Memory(std::span<const uint8_t> image, bool read_only = false);

            uint32_t size() const override;
            uint32_t read(uint32_t address, DataSize size) override;
            void write(uint32_t address, DataSize size, uint32_t data) override;
            bool load(uint32_t address, std::span<const uint8_t> data) override;
        };
    }
}
