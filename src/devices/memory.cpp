#include "devices/memory.hpp"
#include "helpers.hpp"
#include <algorithm>

using namespace M68K;
using namespace DEVICE;

Memory::Memory(uint32_t size, bool read_only) : buffer(size), read_only(read_only) {
    ;
}

Memory::Memory(std::span<const uint8_t> image, bool read_only) : buffer(image.begin(), image.end()), read_only(read_only) {
    ;
}

uint32_t Memory::size() const {
    return static_cast<uint32_t>(this->buffer.size());
}

uint32_t Memory::read(uint32_t address, DataSize size) {
    const uint8_t* ptr = this->buffer.data() + address;
    switch (size) {
        case SIZE_BYTE: return ptr[0];
        case SIZE_WORD: return (uint32_t(ptr[0]) << 8) | ptr[1];
        case SIZE_LONG: return (uint32_t(ptr[0]) << 24) | (uint32_t(ptr[1]) << 16) | (uint32_t(ptr[2]) << 8) | ptr[3];
    }
    return 0;
}

void Memory::write(uint32_t address, DataSize size, uint32_t data) {
    if (this->read_only) {
        return;
    }
    uint8_t* ptr = this->buffer.data() + address;
    switch (size) {
        case SIZE_BYTE: {
            ptr[0] = MASK_8(data);
            break;
        }
        case SIZE_WORD: {
            ptr[0] = MASK_8(data >> 8);
            ptr[1] = MASK_8(data);
            break;
        }
        case SIZE_LONG: {
            ptr[0] = MASK_8(data >> 24);
            ptr[1] = MASK_8(data >> 16);
            ptr[2] = MASK_8(data >> 8);
            ptr[3] = MASK_8(data);
            break;
        }
    }
}

bool Memory::load(uint32_t address, std::span<const uint8_t> data) {
    if ((address > this->buffer.size()) || (data.size() > this->buffer.size() - address)) {
        return false;
    }
    std::copy(data.begin(), data.end(), this->buffer.begin() + address);
    return true;
}
