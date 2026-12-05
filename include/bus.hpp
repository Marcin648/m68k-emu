#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "defines.hpp"
#include "devices.hpp"

namespace M68K {
    struct BusRegion {
        uint32_t start = 0;
        uint32_t end = 0;
        DEVICE::Device* device = nullptr;
    };

    class Bus {
    private:
        static constexpr uint32_t PAGE_SHIFT = 16;
        static constexpr uint32_t PAGE_SIZE = 1u << PAGE_SHIFT;

        std::vector<BusRegion> regions;
        std::vector<std::unique_ptr<DEVICE::Device>> devices;
        std::array<const BusRegion*, MEMORY_SIZE / PAGE_SIZE> pages = {};

        const BusRegion* find(uint32_t address) const;
        void rebuild_pages();
        uint32_t read_slow(uint32_t address, DataSize size);
        bool write_slow(uint32_t address, DataSize size, uint32_t data);

    public:
        Bus() = default;
        Bus(const Bus&) = delete;
        Bus& operator=(const Bus&) = delete;
        Bus(Bus&&) = default;
        Bus& operator=(Bus&&) = default;

        void map(uint32_t start, DEVICE::Device& device);

        template<typename T, typename... Args>
        T& add(uint32_t start, Args&&... args) {
            auto device = std::make_unique<T>(std::forward<Args>(args)...);
            T& device_ref = *device;
            this->map(start, device_ref);
            this->devices.push_back(std::move(device));
            return device_ref;
        }

        void clear();
        const std::vector<BusRegion>& get_regions() const { return this->regions; }

        uint32_t read(uint32_t address, DataSize size);
        bool write(uint32_t address, DataSize size, uint32_t data);
        bool load(uint32_t address, std::span<const uint8_t> data);
    };
}
