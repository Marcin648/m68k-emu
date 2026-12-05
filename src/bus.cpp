#include "bus.hpp"
#include "helpers.hpp"

#include <algorithm>
#include <stdexcept>

using namespace M68K;

void Bus::map(uint32_t start, DEVICE::Device& device) {
    uint32_t size = device.size();
    if ((size == 0) || (start % 2 != 0) || (size % 2 != 0)) {
        throw std::invalid_argument("Bus: device start and size must be even and not zero.");
    }
    if ((start >= MEMORY_SIZE) || (size > MEMORY_SIZE - start)) {
        throw std::invalid_argument("Bus: device exceeds 24-bit address space.");
    }

    uint32_t end = start + size;
    for (const BusRegion& region : this->regions) {
        if ((start < region.end) && (region.start < end)) {
            throw std::invalid_argument("Bus: device overlaps an already mapped region.");
        }
    }

    BusRegion region = {start, end, &device};
    auto position = std::upper_bound(
        this->regions.begin(), this->regions.end(), region,
        [](const BusRegion& left, const BusRegion& right) { return left.start < right.start; }
    );
    this->regions.insert(position, region);
    this->rebuild_pages();
}

void Bus::rebuild_pages() {
    this->pages.fill(nullptr);
    for (const BusRegion& region : this->regions) {
        uint32_t first_page = (region.start + PAGE_SIZE - 1) >> PAGE_SHIFT;
        uint32_t end_page = region.end >> PAGE_SHIFT;
        for (uint32_t page = first_page; page < end_page; page++) {
            this->pages[page] = &region;
        }
    }
}

void Bus::clear() {
    this->regions.clear();
    this->devices.clear();
    this->rebuild_pages();
}

const BusRegion* Bus::find(uint32_t address) const {
    for (const BusRegion& region : this->regions) {
        if ((address >= region.start) && (address < region.end)) {
            return &region;
        }
    }
    return nullptr;
}

uint32_t Bus::read(uint32_t address, DataSize size) {
    address = MASK_ADDR(address);
    const BusRegion* region = this->pages[address >> PAGE_SHIFT];
    if ((region != nullptr) && (address + size <= region->end)) [[likely]] {
        return region->device->read(address - region->start, size);
    }
    return this->read_slow(address, size);
}

uint32_t Bus::read_slow(uint32_t address, DataSize size) {
    const BusRegion* region = this->find(address);
    if (region == nullptr) {
        return 0;
    }
    if (address + size > region->end) {
        uint32_t data = 0;
        for (uint32_t index = 0; index < static_cast<uint32_t>(size); index++) {
            data = (data << 8) | this->read(address + index, SIZE_BYTE);
        }
        return data;
    }
    return region->device->read(address - region->start, size);
}

bool Bus::write(uint32_t address, DataSize size, uint32_t data) {
    address = MASK_ADDR(address);
    const BusRegion* region = this->pages[address >> PAGE_SHIFT];
    if ((region != nullptr) && (address + size <= region->end)) [[likely]] {
        region->device->write(address - region->start, size, data);
        return true;
    }
    return this->write_slow(address, size, data);
}

bool Bus::write_slow(uint32_t address, DataSize size, uint32_t data) {
    const BusRegion* region = this->find(address);
    if (region == nullptr) {
        return false;
    }
    if (address + size > region->end) {
        bool mapped = true;
        for (uint32_t index = 0; index < static_cast<uint32_t>(size); index++) {
            uint32_t shift = (static_cast<uint32_t>(size) - 1 - index) * 8;
            mapped = this->write(address + index, SIZE_BYTE, MASK_8(data >> shift)) && mapped;
        }
        return mapped;
    }
    region->device->write(address - region->start, size, data);
    return true;
}

bool Bus::load(uint32_t address, std::span<const uint8_t> data) {
    address = MASK_ADDR(address);
    while (!data.empty()) {
        const BusRegion* region = this->find(address);
        if (region == nullptr) {
            return false;
        }
        std::size_t count = std::min<std::size_t>(data.size(), region->end - address);
        if (!region->device->load(address - region->start, data.first(count))) {
            return false;
        }
        data = data.subspan(count);
        address += static_cast<uint32_t>(count);
    }
    return true;
}
