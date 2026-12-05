#include <catch2/catch_test_macros.hpp>
#include <stdexcept>
#include <vector>

#include "m68k.hpp"
#include "bus.hpp"
#include "test_helpers.hpp"

using namespace M68K;
using namespace DEVICE;

namespace {
    // I/O device that records the last access.
    class ProbeDevice : public Device {
    public:
        uint32_t last_address = 0xFFFFFFFF;
        DataSize last_size = SIZE_BYTE;
        uint32_t last_data = 0;
        int reads = 0;
        int writes = 0;

        uint32_t size() const override { return 0x10; }

        uint32_t read(uint32_t address, DataSize size) override {
            this->reads++;
            this->last_address = address;
            this->last_size = size;
            return 0xA0 + address;
        }

        void write(uint32_t address, DataSize size, uint32_t data) override {
            this->writes++;
            this->last_address = address;
            this->last_size = size;
            this->last_data = data;
        }
    };
}

// Data access

TEST_CASE("Bus: set and get big endian", "[bus]") {
    Bus bus;
    bus.add<Memory>(0x0000, 0x1000);

    CHECK(bus.write(0x00, SIZE_LONG, 0xAABBCCDD) == true);
    CHECK(bus.read(0x00, SIZE_LONG) == 0xAABBCCDD);
    CHECK(bus.read(0x00, SIZE_WORD) == 0xAABB);
    CHECK(bus.read(0x01, SIZE_BYTE) == 0xBB);
    bus.write(0x02, SIZE_WORD, 0x1122);
    bus.write(0x03, SIZE_BYTE, 0x33);
    CHECK(bus.read(0x00, SIZE_LONG) == 0xAABB1133);
}

TEST_CASE("Bus: long wraps around the 24-bit address space", "[bus]") {
    Bus bus;
    bus.add<Memory>(0x000000, MEMORY_SIZE);

    bus.write(0xFFFFFE, SIZE_LONG, 0xAABBCCDD);
    CHECK(bus.read(0xFFFFFE, SIZE_WORD) == 0xAABB);
    CHECK(bus.read(0x000000, SIZE_WORD) == 0xCCDD);
    CHECK(bus.read(0x01FFFFFE, SIZE_LONG) == 0xAABBCCDD);
}

TEST_CASE("Bus: unmapped address is ignored", "[bus]") {
    Bus bus;
    bus.add<Memory>(0x0000, 0x1000);

    CHECK(bus.read(0x2000, SIZE_WORD) == 0);
    CHECK(bus.write(0x2000, SIZE_WORD, 0xFFFF) == false);
    CHECK(bus.read(0x2000, SIZE_WORD) == 0);

    bus.write(0x0FFE, SIZE_WORD, 0x1234);
    CHECK(bus.read(0x0FFE, SIZE_LONG) == 0x12340000); // half mapped
}

// Mapping

TEST_CASE("Bus: mapping validation", "[bus]") {
    Bus bus;
    bus.add<Memory>(0x1000, 0x1000);
    CHECK_THROWS_AS(bus.add<Memory>(0x1800, 0x1000), std::invalid_argument);   // overlaps end
    CHECK_THROWS_AS(bus.add<Memory>(0x0800, 0x1000), std::invalid_argument);   // overlaps start
    CHECK_THROWS_AS(bus.add<Memory>(0xFFF000, 0x2000), std::invalid_argument); // past 24 bits
    CHECK_THROWS_AS(bus.add<Memory>(0x3001, 0x10), std::invalid_argument);     // odd start
    CHECK_THROWS_AS(bus.add<Memory>(0x3000, 0), std::invalid_argument);
    CHECK_NOTHROW(bus.add<Memory>(0x2000, 0x1000)); // adjacent
    CHECK_NOTHROW(bus.add<Memory>(0x0000, 0x1000));
    CHECK(bus.get_regions().size() == 3);
    CHECK(bus.get_regions().front().start == 0x0000);
    CHECK(bus.get_regions().back().end == 0x3000);

    bus.clear();
    CHECK(bus.get_regions().empty());
}

TEST_CASE("Bus: read only memory ignores writes", "[bus]") {
    std::vector<uint8_t> image = {0x12, 0x34, 0x56, 0x78};
    Bus bus;
    bus.add<Memory>(0x2000, image, true);

    CHECK(bus.read(0x2000, SIZE_LONG) == 0x12345678);
    bus.write(0x2000, SIZE_WORD, 0xFFFF);
    CHECK(bus.read(0x2000, SIZE_LONG) == 0x12345678);
}

TEST_CASE("Bus: map uses the user owned device", "[bus]") {
    Memory ram(0x2000);
    Bus bus;
    bus.map(0x10000, ram);

    bus.write(0x10010, SIZE_WORD, 0xBEEF);
    CHECK(ram.read(0x10, SIZE_WORD) == 0xBEEF);
}

TEST_CASE("Bus: device receives local address and size", "[bus]") {
    ProbeDevice probe;
    Bus bus;
    bus.add<Memory>(0xFF0000, 0x100);
    bus.map(0xFF0100, probe);

    CHECK(bus.read(0xFF0104, SIZE_WORD) == 0xA4);
    CHECK(probe.reads == 1);
    CHECK(probe.last_address == 0x04);
    CHECK(probe.last_size == SIZE_WORD);

    bus.write(0xFF010F, SIZE_BYTE, 0x77);
    CHECK(probe.writes == 1);
    CHECK(probe.last_address == 0x0F);
    CHECK(probe.last_data == 0x77);
}

TEST_CASE("Bus: load into memory, not into I/O or unmapped", "[bus]") {
    ProbeDevice probe;
    Bus bus;
    bus.add<Memory>(0x0000, 0x100);
    bus.add<Memory>(0x0100, 0x100, true);
    bus.map(0x0200, probe);
    std::vector<uint8_t> data = {0xDE, 0xAD, 0xBE, 0xEF};

    CHECK(bus.load(0x00FE, data) == true); // spans RAM -> ROM
    CHECK(bus.read(0x00FE, SIZE_LONG) == 0xDEADBEEF);
    CHECK(bus.load(0x0200, data) == false);
    CHECK(bus.load(0x1000, data) == false);
    CHECK(probe.writes == 0);
}

// CPU integration

TEST_CASE("Bus: CPU access to unmapped address is ignored", "[bus]") {
    CPU cpu;
    cpu.bus.add<Memory>(0x0000, 0x10000);
    cpu.registers.set(REG_PC, SIZE_LONG, 0x400);
    cpu.registers.set(REG_A0, SIZE_LONG, 0x200000);
    cpu.registers.set(REG_D0, SIZE_LONG, 0xFFFFFFFF);
    cpu.bus.write(0x400, SIZE_WORD, 0x3010); // move.w (A0), D0

    cpu.step();
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x402);
    CHECK(cpu.registers.get(REG_D0, SIZE_LONG) == 0xFFFF0000);
    CHECK(cpu.halted == false);
}

TEST_CASE("ELF: load fails without memory mapped", "[elf]") {
    CPU cpu;
    CHECK(cpu.load_elf(M68K_TEST_BINARY_DIR "/fibonacci.elf") == false);
}

TEST_CASE("ELF: load keeps memory map and zero-fills bss", "[elf]") {
    CPU cpu;
    Memory& ram = cpu.bus.add<Memory>(0x0000, 0x20000);
    ram.write(0x3FFC, SIZE_LONG, 0xFFFFFFFF); // inside fibonacci .bss

    CHECK(cpu.load_elf(M68K_TEST_BINARY_DIR "/fibonacci.elf") == true);
    CHECK(cpu.bus.get_regions().size() == 1);
    CHECK(cpu.bus.read(0x3FFC, SIZE_LONG) == 0);
    CHECK(cpu.registers.get_ssp() == 0x20000);
    CHECK(cpu.registers.get(REG_PC, SIZE_LONG) == 0x10044);
}
